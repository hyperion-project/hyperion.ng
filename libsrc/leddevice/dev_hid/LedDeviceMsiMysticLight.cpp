#include "LedDeviceMsiMysticLight.h"

#include <thread>
#include <utility>

#include <QJsonArray>
#include <QJsonDocument>

#include <utils/WaitTime.h>

using namespace msimysticlight;

namespace
{
// Shorter than the 7 s the web UI waits for the reply.
constexpr std::chrono::milliseconds IdentifyTime{5000};

uint16_t boardIdOf(const hid_device_info& device)
{
	return boardId(device.vendor_id, device.product_id,
		device.serial_number != nullptr ? std::wstring_view(device.serial_number) : std::wstring_view());
}

QString boardName(uint16_t id)
{
	return QStringLiteral("MS-%1").arg(id, 4, 16, QLatin1Char('0')).toUpper();
}

bool isAutomatic(const QString& output)
{
	return output.isEmpty() || output.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0;
}

QString hidError(hid_device* device)
{
	const wchar_t* error = hid_error(device);
	return error != nullptr ? QString::fromWCharArray(error) : QStringLiteral("unknown error");
}
}

LedDeviceMsiMysticLight::LedDeviceMsiMysticLight(const QJsonObject& deviceConfig)
	: ProviderHID(deviceConfig)
{
}

LedDevice* LedDeviceMsiMysticLight::construct(const QJsonObject& deviceConfig)
{
	return new LedDeviceMsiMysticLight(deviceConfig);
}

QJsonObject LedDeviceMsiMysticLight::discover(const QJsonObject& /*params*/)
{
	QJsonArray devices;
	for (const auto& [vendorId, productId] : {std::pair{VendorId, uint16_t{0}}, std::pair{CommonVendorId, CommonProductId}})
	{
		hid_device_info* const deviceList = hid_enumerate(vendorId, productId);
		for (const hid_device_info* device = deviceList; device != nullptr; device = device->next)
		{
			// The controller is a Generic Desktop collection. The Linux libusb backend reports no usage page here.
			const uint16_t id = boardIdOf(*device);
			const Board* const board = findBoard(id);
			if (device->path != nullptr && (device->usage_page == 0 || device->usage_page == 0x0001) &&
				board != nullptr)
			{
				QJsonObject maxLedCounts;
				for (int header = 1; header <= 2; ++header)
				{
					if (hasHeader(*board, header))
					{
						maxLedCounts.insert(QString::number(header), MaxHeaderLeds[header - 1]);
					}
				}
				QJsonObject properties = hidDeviceInfoToJson(*device);
				properties.insert("board", boardName(id));
				properties.insert("maxLedCounts", maxLedCounts);
				devices.append(properties);
			}
		}
		hid_free_enumeration(deviceList);
	}

	QJsonObject devicesDiscovered;
	devicesDiscovered.insert("ledDeviceType", _activeDeviceType);
	devicesDiscovered.insert("devices", devices);
	Debug(_log, "MSI Mystic Light controllers discovered: [%s]",
		QJsonDocument(devicesDiscovered).toJson(QJsonDocument::Compact).constData());
	return devicesDiscovered;
}

bool LedDeviceMsiMysticLight::init(const QJsonObject& deviceConfig)
{
	if (!ProviderHID::init(deviceConfig))
	{
		return false;
	}

	_output = _devicePath;
	_config = {getLedCount(), deviceConfig["header"].toInt(Header1),
		deviceConfig["brightness"].toInt(DefaultBrightness),
		deviceConfig["currentLimitMa"].toInt(DefaultCurrentLimitMa)};
	if (!_config.isValid())
	{
		setIsRecoverable(false);
		setInError(QStringLiteral("Invalid MSI Mystic Light configuration: header %1, %2 LEDs, brightness %3%, current limit %4 mA")
			.arg(_config.header).arg(_config.ledCount).arg(_config.brightness).arg(_config.currentLimitMa), false);
		return false;
	}
	return true;
}

int LedDeviceMsiMysticLight::fail(const QString& message, bool isRecoverable)
{
	close();
	setIsRecoverable(isRecoverable);
	setInError(message, isRecoverable);
	return -1;
}

int LedDeviceMsiMysticLight::open()
{
	if (!_config.isValid())
	{
		return -1;
	}

	// Detect the controller on every open: a USB reset can give it a new path.
	_devicePath = _output;
	if (isAutomatic(_output))
	{
		const QJsonArray devices = discover({})["devices"].toArray();
		if (devices.isEmpty())
		{
			return fail(QStringLiteral("No MSI Mystic Light controller of a supported board found"));
		}
		_devicePath = devices.first()["path"].toString();
	}

	if (ProviderHID::open() < 0)
	{
		return -1;
	}

	const hid_device_info* const device = hid_get_device_info(_deviceHandle);
	const uint16_t id = device != nullptr ? boardIdOf(*device) : 0;
	const Board* const board = findBoard(id);
	if (board == nullptr)
	{
		return fail(QStringLiteral("%1 is not the MSI Mystic Light controller of a supported board").arg(_devicePath), false);
	}
	if (!hasHeader(*board, _config.header))
	{
		return fail(QStringLiteral("%1 has no addressable header %2").arg(boardName(id)).arg(_config.header), false);
	}

	// Windows may report one byte more than the report holds, as OpenRGB notes.
	std::array<uint8_t, std::tuple_size_v<Settings> + 1> received{SettingsReportId};
	const int length = hid_get_feature_report(_deviceHandle, received.data(), received.size());
	if (length < 0)
	{
		return fail(QStringLiteral("Failed to read the MSI Mystic Light settings: %1").arg(hidError(_deviceHandle)));
	}
	if (length < static_cast<int>(std::tuple_size_v<Settings>) || received.front() != SettingsReportId)
	{
		return fail(QStringLiteral("%1 did not return a 185-byte Mystic Light settings report").arg(boardName(id)), false);
	}

	Settings settings{};
	std::copy_n(received.begin(), settings.size(), settings.begin());
	_boardSettings = settings;
	_boardSettings.back() = 0; // Keep a restore out of flash.
	selectDirectMode(settings, _config);
	if (!send(settings) || !send(blackFrame(_config.header)))
	{
		return fail(QStringLiteral("Failed to select the MSI Mystic Light direct mode: %1").arg(hidError(_deviceHandle)));
	}

	const QString currentLimit = _config.currentLimitMa == 0 ? QStringLiteral("disabled") :
		QStringLiteral("%1 mA").arg(_config.currentLimitMa);
	Info(_log, "MSI Mystic Light %s on %s: header %d in direct mode, %d LEDs, brightness %d%%, current limit %s",
		QSTRING_CSTR(boardName(id)), QSTRING_CSTR(_devicePath), _config.header, _config.ledCount,
		_config.brightness, QSTRING_CSTR(currentLimit));
	return 0;
}

void LedDeviceMsiMysticLight::identify(const QJsonObject& params)
{
	if (!init(params))
	{
		return;
	}
	Info(_log, "Identify %s: all LEDs of header %d, every 10th red, every 50th blue",
		QSTRING_CSTR(_activeDeviceType), _config.header);
	if (open() < 0)
	{
		return;
	}

	Config ruler = _config;
	ruler.ledCount = MaxHeaderLeds[_config.header - 1];
	if (send(encodeFrame(ruler, rulerColors<ColorRgb>())))
	{
		wait(IdentifyTime);
	}
	// Hand the header back to the effect the board ran before.
	if (!send(blackFrame(_config.header)) || !send(_boardSettings))
	{
		Warning(_log, "Failed to restore the MSI Mystic Light settings: %s", QSTRING_CSTR(hidError(_deviceHandle)));
	}
	close();
}

template<size_t Size>
bool LedDeviceMsiMysticLight::send(const std::array<uint8_t, Size>& report)
{
	// OpenRGB leaves the controller 13 ms between reports. Waiting here instead of using
	// the latch time keeps the last frame of a burst, which the base class would drop.
	std::this_thread::sleep_until(_nextReport);
	const int sent = hid_send_feature_report(_deviceHandle, report.data(), report.size());
	_nextReport = std::chrono::steady_clock::now() + ReportGap;
	return sent == static_cast<int>(Size);
}

int LedDeviceMsiMysticLight::write(const QVector<ColorRgb>& ledValues)
{
	if (_deviceHandle == nullptr)
	{
		return -1;
	}
	if (send(encodeFrame(_config, ledValues)))
	{
		return 0;
	}

	// A USB reset or resume replaces the device. Reopen it whenever output is enabled,
	// including after a failed blackout while Hyperion has switched the idle device off.
	const QString error = QStringLiteral("Failed to send the MSI Mystic Light frame: %1").arg(hidError(_deviceHandle));
	const bool wasEnabled = _isEnabled;
	setInError(error);
	close();
	if (wasEnabled)
	{
		startEnableAttemptsTimer();
	}
	return -1;
}
