#include "LedDeviceUsbRgb.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QMutex>
#include <QMutexLocker>

#include <utils/WaitTime.h>

namespace
{
constexpr int DefaultBrightness = 80;
constexpr int DefaultCurrentLimitMa = 2500;
// Shorter than the 7 s the web UI waits for the reply.
constexpr std::chrono::milliseconds IdentifyTime{5000};

/// Report I/O through hidapi.
class HidApiDevice : public UsbRgbController::Hid
{
public:
	explicit HidApiDevice(hid_device* device) : _device(device) {}

	int sendFeatureReport(const uint8_t* data, size_t length) override { return hid_send_feature_report(_device, data, length); }
	int getFeatureReport(uint8_t* data, size_t length) override { return hid_get_feature_report(_device, data, length); }
	int write(const uint8_t* data, size_t length) override { return hid_write(_device, data, length); }
	int read(uint8_t* data, size_t length, int timeoutMs) override { return hid_read_timeout(_device, data, length, timeoutMs); }

	std::string error() override
	{
		const wchar_t* const error = hid_error(_device);
		return error != nullptr ? QString::fromWCharArray(error).toStdString() : std::string("unknown error");
	}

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
	id.interfaceNumber = info.interface_number;
	id.serialNumber = info.serial_number != nullptr ? info.serial_number : L"";
	id.product = info.product_string != nullptr ? info.product_string : L"";
	return id;
}

QJsonObject describe(const UsbRgbController& controller)
{
	QJsonArray headers;
	for (const UsbRgbController::Header& header : controller.headers())
	{
		headers.append(QJsonObject{
			{"number", header.number},
			{"name", QString::fromStdString(header.name)},
			{"maxLeds", header.maxLeds}});
	}
	return {
		{"vendor", QString::fromStdString(controller.vendor())},
		{"board", QString::fromStdString(controller.board())},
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
	hid_device_info* const deviceList = hid_enumerate(0, 0);
	for (const hid_device_info* info = deviceList; info != nullptr; info = info->next)
	{
		const UsbRgbController::DeviceId id = deviceIdOf(*info);
		if (info->path == nullptr || !UsbRgbController::isSupported(id))
		{
			continue;
		}

		const QString path = QString::fromUtf8(info->path);
		QJsonObject controller;
		{
			const QMutexLocker locker(&openControllersMutex);
			controller = openControllers.value(path);
		}
		if (controller.isEmpty())
		{
			hid_device* const device = hid_open_path(info->path);
			if (device == nullptr)
			{
				Debug(_log, "Cannot open %s to read its headers", QSTRING_CSTR(path));
				continue;
			}
			HidApiDevice hid(device);
			const std::unique_ptr<UsbRgbController> candidate = UsbRgbController::create(id, hid);
			if (candidate->probe())
			{
				controller = describe(*candidate);
			}
			else
			{
				Debug(_log, "%s: %s", QSTRING_CSTR(path), candidate->lastError().c_str());
			}
			hid_close(device);
		}
		if (!controller.isEmpty())
		{
			QJsonObject properties = hidDeviceInfoToJson(*info);
			for (auto it = controller.begin(); it != controller.end(); ++it)
			{
				properties.insert(it.key(), it.value());
			}
			devices.append(properties);
		}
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

int LedDeviceUsbRgb::fail(const QString& message, bool isRecoverable)
{
	close();
	setIsRecoverable(isRecoverable);
	setInError(message, isRecoverable);
	return -1;
}

int LedDeviceUsbRgb::open()
{
	// Detect the controller on every open: a USB reset can give it a new path.
	_devicePath = _output;
	if (isAutomatic(_output))
	{
		const QJsonArray devices = discover({})["devices"].toArray();
		if (devices.isEmpty())
		{
			return fail(QStringLiteral("No supported USB RGB controller found"));
		}
		_devicePath = devices.first()["path"].toString();
	}

	if (ProviderHID::open() < 0)
	{
		return -1;
	}

	const hid_device_info* const info = hid_get_device_info(_deviceHandle);
	_hid = std::make_unique<HidApiDevice>(_deviceHandle);
	_controller = info != nullptr ? UsbRgbController::create(deviceIdOf(*info), *_hid) : nullptr;
	if (_controller == nullptr)
	{
		return fail(QStringLiteral("%1 is not a supported USB RGB controller").arg(_devicePath), false);
	}
	if (!_controller->probe())
	{
		return fail(QString::fromStdString(_controller->lastError()));
	}

	const UsbRgbController::Header* const header = _controller->findHeader(_header);
	const QString board = QString::fromStdString(_controller->vendor() + " " + _controller->board());
	if (header == nullptr)
	{
		return fail(QStringLiteral("%1 has no addressable header %2").arg(board).arg(_header), false);
	}
	if (getLedCount() > header->maxLeds)
	{
		return fail(QStringLiteral("%1 of %2 takes up to %3 LEDs, not %4")
			.arg(QString::fromStdString(header->name), board).arg(header->maxLeds).arg(getLedCount()), false);
	}

	const QMutexLocker locker(&openControllersMutex);
	openControllers.insert(_devicePath, describe(*_controller));
	return 0;
}

int LedDeviceUsbRgb::close()
{
	if (_controller != nullptr)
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
	if (_controller == nullptr)
	{
		return false;
	}
	if (_controller->isStarted())
	{
		return true;
	}
	if (!_controller->start(_header, getLedCount()) || (!_lastFrame.empty() && !_controller->write(_lastFrame)))
	{
		fail(QString::fromStdString(_controller->lastError()));
		return false;
	}

	const QString currentLimit = _currentLimitMa == 0 ? QStringLiteral("disabled") : QStringLiteral("%1 mA").arg(_currentLimitMa);
	Info(_log, "%s %s on %s: %s in per-LED mode, %d LEDs, brightness %d%%, current limit %s",
		_controller->vendor().c_str(), _controller->board().c_str(), QSTRING_CSTR(_devicePath),
		_controller->findHeader(_header)->name.c_str(), getLedCount(), _brightness, QSTRING_CSTR(currentLimit));
	return true;
}

bool LedDeviceUsbRgb::restoreState()
{
	if (_controller != nullptr && !_controller->stop())
	{
		Warning(_log, "Failed to restore the controller state: %s", _controller->lastError().c_str());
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

	const int ledCount = _controller->findHeader(_header)->maxLeds;
	std::vector<ColorRgb> ruler = UsbRgbController::ruler(ledCount);
	UsbRgbController::scale(ruler, _brightness, _currentLimitMa);
	if (!_controller->start(_header, ledCount) || !_controller->write(ruler))
	{
		Warning(_log, "Identify failed: %s", _controller->lastError().c_str());
	}
	else
	{
		wait(IdentifyTime);
	}
	restoreState();
	close();
}

int LedDeviceUsbRgb::write(const QVector<ColorRgb>& ledValues)
{
	if (_controller == nullptr)
	{
		return -1;
	}

	_lastFrame.assign(ledValues.begin(), ledValues.end());
	_lastFrame.resize(static_cast<size_t>(getLedCount()), ColorRgb{0, 0, 0});
	UsbRgbController::scale(_lastFrame, _brightness, _currentLimitMa);
	if (_controller->write(_lastFrame))
	{
		return 0;
	}

	// A USB reset or resume replaces the device. Reopen it whenever output is enabled,
	// including after a failed blackout while Hyperion has switched the idle device off.
	const QString error = QString::fromStdString(_controller->lastError());
	const bool wasEnabled = _isEnabled;
	setInError(error);
	close();
	if (wasEnabled)
	{
		startEnableAttemptsTimer();
	}
	return -1;
}
