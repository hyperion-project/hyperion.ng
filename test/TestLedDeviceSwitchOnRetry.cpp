// The checks must also run in release builds.
#undef NDEBUG
#include <cassert>

#include <leddevice/LedDevice.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonObject>
#include <QTimer>

// A LED device whose switch-on can be made to fail, as LedDeviceWled::storeState() does when
// the device does not answer the state request in time.
class FakeLedDevice : public LedDevice
{
public:
	explicit FakeLedDevice(const QJsonObject& config) : LedDevice(config) {}

	int failuresLeft{0};
	bool failRecoverable{true};
	int switchOnTries{0};

protected:
	int write(const QVector<ColorRgb>& /*ledValues*/) override { return 0; }

	bool storeState() override
	{
		++switchOnTries;
		if (failuresLeft > 0)
		{
			--failuresLeft;
			setInError("Retrieving device properties failed with error: 'Network request timeout error'", failRecoverable);
			return false;
		}
		return true;
	}
};

namespace
{
QJsonObject config()
{
	return QJsonObject{
		{"type", "fake"},
		{"hardwareLedCount", 1},
		{"enableAttempts", 2},
		{"enableAttemptsInterval", 1}
	};
}

void waitMs(int ms)
{
	QEventLoop loop;
	QTimer::singleShot(ms, &loop, &QEventLoop::quit);
	loop.exec();
}

// An enabled device that is switched off, as Hyperion does when its last source goes away.
void startEnabledAndSwitchOff(FakeLedDevice& device)
{
	device.start();
	assert(device.componentState());
	device.switchOff();
	device.switchOnTries = 0;
}
}

int main(int argc, char** argv)
{
	QCoreApplication app(argc, argv);

	// A transient error while switching on an enabled device is retried, and the device is
	// enabled again (before the fix it stayed disabled for good).
	{
		FakeLedDevice device(config());
		startEnabledAndSwitchOff(device);
		device.failuresLeft = 1;
		assert(!device.switchOn());
		assert(!device.componentState());
		assert(device.isInError());
		waitMs(1500);
		assert(device.componentState());
		assert(!device.isInError());
		assert(device.switchOnTries == 2);
	}

	// A non-recoverable error is not retried.
	{
		FakeLedDevice device(config());
		startEnabledAndSwitchOff(device);
		device.failuresLeft = 1;
		device.failRecoverable = false;
		assert(!device.switchOn());
		waitMs(1500);
		assert(!device.componentState());
		assert(device.switchOnTries == 1);
	}

	// A lasting error is retried enableAttempts times, then the device stays disabled.
	{
		FakeLedDevice device(config());
		startEnabledAndSwitchOff(device);
		device.failuresLeft = 100;
		assert(!device.switchOn());
		waitMs(3500);
		assert(!device.componentState());
		assert(device.switchOnTries == 3);
	}

	// A failure while enabling is retried by enable() alone: switchOn() does not schedule a
	// second retry, so all enableAttempts are used.
	{
		FakeLedDevice device(config());
		device.failuresLeft = 100;
		device.start();
		waitMs(3500);
		assert(!device.componentState());
		assert(device.switchOnTries == 3);
	}

	// Disabling the device cancels a pending retry.
	{
		FakeLedDevice device(config());
		startEnabledAndSwitchOff(device);
		device.failuresLeft = 1;
		assert(!device.switchOn());
		device.disable();
		waitMs(1500);
		assert(!device.componentState());
		assert(device.switchOnTries == 1);
	}

	return 0;
}
