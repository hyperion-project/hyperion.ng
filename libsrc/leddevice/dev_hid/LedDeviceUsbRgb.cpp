#include "LedDeviceUsbRgb.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>

#include <utils/WaitTime.h>

namespace
{
constexpr int DefaultBrightness = 80;
constexpr int DefaultCurrentLimitMa = 2500;
// Shorter than the 7 s the web UI waits for the reply.
constexpr int IdentifyTimeMs = 5000;

/// The text of a hidapi error, or of the last failed open or enumeration for no device.
QString hidErrorText(hid_device* device)
{
	const wchar_t* const error = hid_error(device);
	return error != nullptr ? QString::fromWCharArray(error) : QStringLiteral("unknown error");
}

/// Report I/O through hidapi.
class HidApiDevice : public UsbRgbController::Hid
{
public:
	using Report = UsbRgbController::Report;

	explicit HidApiDevice(hid_device* device) : _device(device) {}

	int sendFeatureReport(const Report& report) override
	{
		return hid_send_feature_report(_device, report.constData(), static_cast<size_t>(report.size()));
	}
	int getFeatureReport(Report& report) override
	{
		return hid_get_feature_report(_device, report.data(), static_cast<size_t>(report.size()));
	}
	int write(const Report& report) override
	{
		return hid_write(_device, report.constData(), static_cast<size_t>(report.size()));
	}
	int read(Report& report, int timeoutMs) override
	{
		return hid_read_timeout(_device, report.data(), static_cast<size_t>(report.size()), timeoutMs);
	}
	QString error() override { return hidErrorText(_device); }

private:
	hid_device* _device;
};

UsbRgbController::DeviceId deviceIdOf(const hid_device_info& info)
{
	UsbRgbController::DeviceId id;
	id.vendorId = info.vendor_id;
	id.productId = info.product_id;
	id.usagePage = info.usage_page;
	id.usage = info.usage;
	id.serialNumber = info.serial_number != nullptr ? QString::fromWCharArray(info.serial_number) : QString();
	id.product = info.product_string != nullptr ? QString::fromWCharArray(info.product_string) : QString();
	return id;
}

/// The supported controller at a path, as the enumeration lists it. With hidraw it lists a device
/// once for each top-level collection, the libusb backend lists no usage, and hid_get_device_info()
/// names only the first collection, which is not the RGB one of Gigabyte's IT5701/IT5702.
bool findDeviceId(const QString& path, UsbRgbController::DeviceId& id)
{
	const QByteArray encodedPath = path.toUtf8();
	bool found = false;
	hid_device_info* const deviceList = hid_enumerate(0, 0);
	for (const hid_device_info* info = deviceList; info != nullptr && !found; info = info->next)
	{
		if (info->path != nullptr && encodedPath == info->path)
		{
			id = deviceIdOf(*info);
			found = UsbRgbController::isSupported(id);
		}
	}
	hid_free_enumeration(deviceList);
	return found;
}

QJsonObject describe(const UsbRgbController& controller)
{
	QJsonArray headers;
	for (const UsbRgbController::Header& header : controller.headers())
	{
		QJsonObject description{
			{"number", header.number},
			{"name", header.name},
			{"maxLeds", header.maxLeds}};
		if (controller.supportsRgbw())
		{
			description.insert("maxRgbwLeds", controller.maxLeds(header, UsbRgbController::LedType::Rgbw));
		}
		headers.append(description);
	}
	return {
		{"vendor", controller.vendor()},
		{"board", controller.board()},
		{"headers", headers}};
}

// Controllers opened by a device of this process. The discovery reports them as they are
// instead of sending requests in between the frames.
QMutex openControllersMutex;
QMap<QString, QJsonObject> openControllers;

bool isAutomatic(const QString& output)
{
	return output.isEmpty() || output.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0;
}
}

LedDeviceUsbRgb::LedDeviceUsbRgb(const QJsonObject& deviceConfig)
	: ProviderHID(deviceConfig)
{
}

LedDeviceUsbRgb::~LedDeviceUsbRgb()
{
	close();
}

LedDevice* LedDeviceUsbRgb::construct(const QJsonObject& deviceConfig)
{
	return new LedDeviceUsbRgb(deviceConfig);
}

QJsonObject LedDeviceUsbRgb::discover(const QJsonObject& /*params*/)
{
	QJsonArray devices;
	QSet<QString> paths;
	hid_device_info* const deviceList = hid_enumerate(0, 0);
	for (const hid_device_info* info = deviceList; info != nullptr; info = info->next)
	{
		const UsbRgbController::DeviceId id = deviceIdOf(*info);
		if (info->path == nullptr || !UsbRgbController::isSupported(id))
		{
			continue;
		}

		// A device with more than one top-level collection comes once for each.
		const QString path = QString::fromUtf8(info->path);
		if (paths.contains(path))
		{
			continue;
		}
		paths.insert(path);

		QJsonObject controller;
		{
			const QMutexLocker locker(&openControllersMutex);
			controller = openControllers.value(path);
		}
		if (controller.isEmpty())
		{
			// The controller sends nothing before probe(), so it can name its vendor without access.
			hid_device* const device = hid_open_path(info->path);
			HidApiDevice hid(device);
			const QScopedPointer<UsbRgbController> candidate(UsbRgbController::create(id, hid));
			if (device == nullptr)
			{
				const QString error = hidErrorText(nullptr);
				Warning(_log, "Identified device candidate [VID %04x, PID %04x] but cannot open %s to read its headers: %s",
					info->vendor_id, info->product_id, QSTRING_CSTR(path), QSTRING_CSTR(error));
				controller = {{"vendor", candidate->vendor()}, {"error", error}};
			}
			else
			{
				if (candidate->probe())
				{
					controller = describe(*candidate);
				}
				else
				{
					Debug(_log, "Device candidate [VID %04x, PID %04x] %s failed with: %s",
						info->vendor_id, info->product_id, QSTRING_CSTR(path), QSTRING_CSTR(candidate->lastError()));
					controller = {{"vendor", candidate->vendor()}, {"error", candidate->lastError()}};
				}
				hid_close(device);
			}
		}

		QJsonObject properties = hidDeviceInfoToJson(*info);
		for (auto it = controller.begin(); it != controller.end(); ++it)
		{
			properties.insert(it.key(), it.value());
		}
		devices.append(properties);
	}
	hid_free_enumeration(deviceList);

	QJsonObject devicesDiscovered;
	devicesDiscovered.insert("ledDeviceType", _activeDeviceType);
	devicesDiscovered.insert("devices", devices);
	Debug(_log, "USB RGB controllers discovered: [%s]", QJsonDocument(devicesDiscovered).toJson(QJsonDocument::Compact).constData());
	return devicesDiscovered;
}

bool LedDeviceUsbRgb::init(const QJsonObject& deviceConfig)
{
	if (!ProviderHID::init(deviceConfig))
	{
		return false;
	}

	_output = _devicePath;
	_header = deviceConfig["header"].toInt(1);
	_brightness = deviceConfig["brightness"].toInt(DefaultBrightness);
	_currentLimitMa = deviceConfig["currentLimitMa"].toInt(DefaultCurrentLimitMa);
	_isRestoreOrigState = deviceConfig["restoreOriginalState"].toBool(true);

	const QString whiteAlgorithm = deviceConfig["whiteAlgorithm"].toString("white_off");
	_whiteAlgorithm = RGBW::stringToWhiteAlgorithm(whiteAlgorithm);
	_whiteTemperature = qBound(ColorTemperature::MINIMUM, deviceConfig["whiteTemperature"].toInt(ColorTemperature::DEFAULT),
		ColorTemperature::MAXIMUM);
	if (_whiteAlgorithm == RGBW::WhiteAlgorithm::INVALID)
	{
		setIsRecoverable(false);
		setInError(QStringLiteral("Unknown white LED algorithm: %1").arg(whiteAlgorithm), false);
		return false;
	}

	const int ledCount = getLedCount();
	if (_header < 1 || _brightness < 0 || _brightness > 100 ||
		(_currentLimitMa != 0 && _currentLimitMa < UsbRgbController::minimumCurrentLimitMa(ledCount)))
	{
		setIsRecoverable(false);
		setInError(QStringLiteral("Invalid USB RGB configuration: header %1, %2 LEDs, brightness %3%, current limit %4 mA")
			.arg(_header).arg(ledCount).arg(_brightness).arg(_currentLimitMa), false);
		return false;
	}
	return true;
}

int LedDeviceUsbRgb::fail(QString message, bool isRecoverable) //NOLINT(performance-unnecessary-value-param)
{
	close();
	setIsRecoverable(isRecoverable);
	setInError(message, isRecoverable);
	return -1;
}

UsbRgbController::LedType LedDeviceUsbRgb::ledType() const
{
	return _whiteAlgorithm == RGBW::WhiteAlgorithm::WHITE_OFF ? UsbRgbController::LedType::Rgb : UsbRgbController::LedType::Rgbw;
}

bool LedDeviceUsbRgb::sendFrame(const QVector<ColorRgb>& colors)
{
	if (ledType() == UsbRgbController::LedType::Rgb)
	{
		QVector<ColorRgb> frame = colors;
		UsbRgbController::scale(frame, _brightness, _currentLimitMa);
		return _controller->write(frame);
	}

	// Scaled after the conversion, so that the current estimate includes the white LEDs.
	QVector<ColorRgbw> frame;
	frame.reserve(colors.size());
	for (const ColorRgb& color : colors)
	{
		ColorRgbw rgbw;
		RGBW::Rgb_to_Rgbw(color, &rgbw, _whiteAlgorithm, _whiteTemperature);
		frame.append(rgbw);
	}
	UsbRgbController::scale(frame, _brightness, _currentLimitMa);
	return _controller->write(frame);
}

int LedDeviceUsbRgb::open()
{
	// Detect the controller on every open: a USB reset can give it a new path.
	_devicePath = _output;
	if (isAutomatic(_output))
	{
		_devicePath.clear();
		QString problem;
		const QJsonArray devices = discover({})["devices"].toArray();
		for (const QJsonValue& value : devices)
		{
			const QJsonObject device = value.toObject();
			if (!device.contains("error"))
			{
				_devicePath = device["path"].toString();
				break;
			}
			if (problem.isEmpty())
			{
				problem = QStringLiteral("%1 controller %2 cannot be used: %3")
					.arg(device["vendor"].toString(), device["path"].toString(), device["error"].toString());
			}
		}
		if (_devicePath.isEmpty())
		{
			// Retries cannot help a setup without a usable controller. But a controller that was
			// open comes back after a USB reset, and its device node may need a moment for its rights.
			return fail(problem.isEmpty() ? QStringLiteral("No supported USB RGB controller found") : problem, _wasOpened);
		}
	}

	if (ProviderHID::open() < 0)
	{
		return -1;
	}

	UsbRgbController::DeviceId id;
	_hid.reset(new HidApiDevice(_deviceHandle));
	_controller.reset(findDeviceId(_devicePath, id) ? UsbRgbController::create(id, *_hid) : nullptr);
	if (_controller.isNull())
	{
		return fail(QStringLiteral("%1 is not a supported USB RGB controller").arg(_devicePath), false);
	}
	if (!_controller->probe())
	{
		return fail(_controller->lastError());
	}

	const UsbRgbController::Header* const header = _controller->findHeader(_header);
	const QString board = QStringLiteral("%1 %2").arg(_controller->vendor(), _controller->board());
	if (header == nullptr)
	{
		return fail(QStringLiteral("%1 has no addressable header %2").arg(board, QString::number(_header)), false);
	}
	const int maxLeds = _controller->maxLeds(*header, ledType());
	if (maxLeds == 0)
	{
		return fail(QStringLiteral("%1 cannot drive RGBW LEDs, the white LED algorithm must be off").arg(board), false);
	}
	if (getLedCount() > maxLeds)
	{
		return fail(QStringLiteral("%1 of %2 takes up to %3 %4 LEDs, not %5")
			.arg(header->name, board, QString::number(maxLeds), UsbRgbController::ledTypeName(ledType()),
				QString::number(getLedCount())), false);
	}

	_wasOpened = true;
	const QMutexLocker locker(&openControllersMutex);
	openControllers.insert(_devicePath, describe(*_controller));
	return 0;
}

int LedDeviceUsbRgb::close()
{
	if (!_controller.isNull())
	{
		const QMutexLocker locker(&openControllersMutex);
		openControllers.remove(_devicePath);
	}
	_controller.reset();
	_hid.reset();
	return ProviderHID::close();
}

bool LedDeviceUsbRgb::powerOn()
{
	if (_controller.isNull())
	{
		return false;
	}
	if (_controller->isStarted())
	{
		return true;
	}
	if (!_controller->start(_header, getLedCount(), _isRestoreOrigState, ledType()) || (!_lastFrame.isEmpty() && !sendFrame(_lastFrame)))
	{
		fail(_controller->lastError());
		return false;
	}

	const QString currentLimit = _currentLimitMa == 0 ? QStringLiteral("disabled") : QStringLiteral("%1 mA").arg(_currentLimitMa);
	Info(_log, "%s %s on %s: %s in per-LED mode, %d%s LEDs, brightness %d%%, current limit %s",
		QSTRING_CSTR(_controller->vendor()), QSTRING_CSTR(_controller->board()), QSTRING_CSTR(_devicePath),
		QSTRING_CSTR(_controller->findHeader(_header)->name), getLedCount(),
		ledType() == UsbRgbController::LedType::Rgbw ? " RGBW" : "", _brightness, QSTRING_CSTR(currentLimit));
	return true;
}

bool LedDeviceUsbRgb::restoreState()
{
	if (!_controller.isNull() && !_controller->stop())
	{
		Warning(_log, "Failed to restore the controller state: %s", QSTRING_CSTR(_controller->lastError()));
	}
	return true;
}

void LedDeviceUsbRgb::identify(const QJsonObject& params)
{
	if (!init(params))
	{
		return;
	}
	Info(_log, "Identify %s: all LEDs of header %d, every 10th red, every 50th blue", QSTRING_CSTR(_activeDeviceType), _header);
	if (open() < 0)
	{
		return;
	}

	const int ledCount = _controller->maxLeds(*_controller->findHeader(_header), ledType());
	if (!_controller->start(_header, ledCount, true, ledType()) || !sendFrame(UsbRgbController::ruler(ledCount)))
	{
		Warning(_log, "Identify failed: %s", QSTRING_CSTR(_controller->lastError()));
	}
	else
	{
		wait(IdentifyTimeMs);
	}
	restoreState();
	close();
}

int LedDeviceUsbRgb::write(const QVector<ColorRgb>& ledValues)
{
	if (_controller.isNull())
	{
		return -1;
	}

	_lastFrame = ledValues;
	_lastFrame.resize(getLedCount());
	if (sendFrame(_lastFrame))
	{
		return 0;
	}

	// A USB reset or resume replaces the device. Reopen it whenever output is enabled,
	// including after a failed blackout while Hyperion has switched the idle device off.
	const QString error = _controller->lastError();
	const bool wasEnabled = _isEnabled;
	setInError(error);
	close();
	if (wasEnabled)
	{
		startEnableAttemptsTimer();
	}
	return -1;
}
