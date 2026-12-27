// The checks must also run in release builds.
#undef NDEBUG
#include <cassert>

#include <leddevice/LedDevice.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonObject>
#include <QTimer>

#include <functional>

// A LED device whose switch-on can be made to fail, as LedDeviceWled::storeState() does when
// the device does not answer the state request in time.
class FakeLedDevice : public LedDevice
{
public:
	explicit FakeLedDevice(const QJsonObject& config) : LedDevice(config) {}

	int failuresLeft{0};
	bool failRecoverable{true};
	int switchOnTries{0};
	// Network devices (dev_net) mark themselves recoverable each time they are opened.
	bool recoverableOnOpen{false};
	// LedDevicePhilipsHue starts rewriting when its stream is open, before any LED values are written.
	int rewriteTimeOnSwitchOn{0};
	int writes{0};
	QVector<ColorRgb> writtenValues;
	// Called by write() with the number of writes so far
	std::function<void(int)> onWrite;

	bool switchOn() override
	{
		const bool isOn = LedDevice::switchOn();
		if (isOn && rewriteTimeOnSwitchOn > 0)
		{
			setRewriteTime(rewriteTimeOnSwitchOn);
		}
		return isOn;
	}

protected:
	int open() override
	{
		if (recoverableOnOpen)
		{
			setIsRecoverable(true);
		}
		return LedDevice::open();
	}

	int write(const QVector<ColorRgb>& ledValues) override
	{
		++writes;
		writtenValues = ledValues;
		if (onWrite)
		{
			onWrite(writes);
		}
		return 0;
	}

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

	// A network device, which marks itself recoverable when opened, retries a recoverable
	// switch-on error and is enabled again.
	{
		FakeLedDevice device(config());
		device.recoverableOnOpen = true;
		startEnabledAndSwitchOff(device);
		device.failuresLeft = 1;
		assert(!device.switchOn());
		waitMs(1500);
		assert(device.componentState());
		assert(device.switchOnTries == 2);
	}

	// A network device does not retry a non-recoverable error while switching on an enabled
	// device, although it was opened as recoverable.
	{
		FakeLedDevice device(config());
		device.recoverableOnOpen = true;
		startEnabledAndSwitchOff(device);
		device.failuresLeft = 1;
		device.failRecoverable = false;
		assert(!device.switchOn());
		waitMs(1500);
		assert(!device.componentState());
		assert(device.switchOnTries == 1);
	}

	// A network device does not retry a non-recoverable error while enabling either.
	{
		FakeLedDevice device(config());
		device.recoverableOnOpen = true;
		device.failuresLeft = 100;
		device.failRecoverable = false;
		device.start();
		waitMs(1500);
		assert(!device.componentState());
		assert(device.switchOnTries == 1);
	}

	// LED values that arrive after the first rewrite interval are written (before the fix all
	// updates were dropped from then on).
	{
		FakeLedDevice device(config());
		device.rewriteTimeOnSwitchOn = 50;
		device.start();
		assert(device.componentState());
		waitMs(200);
		assert(device.writes == 0);
		device.updateLeds({ColorRgb::RED});
		waitMs(20);
		assert(device.writes >= 1);
	}

	const QVector<ColorRgb> red{ColorRgb::RED};
	const QVector<ColorRgb> blue{ColorRgb::BLUE};

	// The last update is written, if it arrives while the device is still writing the one before
	// (the write of a network device runs an event loop).
	{
		FakeLedDevice device(config());
		device.start();
		device.onWrite = [&](int writes) {
			if (writes == 1)
			{
				device.updateLeds(blue);
				waitMs(20);
			}
		};
		device.updateLeds(red);
		waitMs(100);
		assert(device.writes == 2);
		assert(device.writtenValues == blue);
	}

	// The last update is written after the latch time, if it arrives before the latch time is over.
	{
		QJsonObject latchConfig = config();
		latchConfig["latchTime"] = 50;
		FakeLedDevice device(latchConfig);
		device.start();
		waitMs(60);
		device.updateLeds(red);
		waitMs(10);
		assert(device.writes == 1);
		device.updateLeds(blue);
		waitMs(10);
		assert(device.writes == 1);
		waitMs(100);
		assert(device.writes == 2);
		assert(device.writtenValues == blue);
	}

	// The same for an update shortly after a rewrite, and rewriting goes on.
	{
		QJsonObject rewriteConfig = config();
		rewriteConfig["latchTime"] = 20;
		rewriteConfig["rewriteTime"] = 60;
		FakeLedDevice device(rewriteConfig);
		device.start();
		device.onWrite = [&](int writes) {
			if (writes == 2)
			{
				QTimer::singleShot(5, &device, [&]() { device.updateLeds(blue); });
			}
		};
		device.updateLeds(red);
		waitMs(500);
		assert(device.writes >= 5);
		assert(device.writtenValues == blue);
	}

	// Values for a device that is switched on again while it is still being switched off are not
	// overwritten with black.
	{
		QJsonObject latchConfig = config();
		latchConfig["latchTime"] = 50;
		FakeLedDevice device(latchConfig);
		device.start();
		waitMs(60);
		device.updateLeds(red);
		waitMs(60);
		QTimer::singleShot(10, &device, [&]() {
			device.switchOn();
			device.updateLeds(blue);
		});
		device.switchOff();
		waitMs(100);
		assert(device.writtenValues == blue);
		device.switchOff();
		assert(device.writtenValues == QVector<ColorRgb>{ColorRgb::BLACK});
	}

	return 0;
}
