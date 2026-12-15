#include <leddevice/LedDeviceWrapper.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThread>

#include <iostream>

#include <utils/MemoryTracker.h>

int main(int argc, char** argv)
{
	setTracingLogPattern();

	QCoreApplication app(argc, argv);
	QTemporaryDir directory;
	if (!directory.isValid())
	{
		std::cerr << "Could not create temporary directory\n";
		return 1;
	}

	LedDeviceWrapper wrapper{QSharedPointer<IHyperion>()};
	int stopped = 0;
	QObject::connect(&wrapper, &LedDeviceWrapper::isStopped, [&stopped]() { ++stopped; });
	const QJsonObject config{
		{QStringLiteral("type"), QStringLiteral("file")},
		{QStringLiteral("output"), directory.filePath(QStringLiteral("leds.txt"))},
		{QStringLiteral("hardwareLedCount"), 1}
	};

	auto waitForEnabled = [&wrapper]() {
		QElapsedTimer timer;
		timer.start();
		while (!wrapper.isEnabled() && timer.elapsed() < 5000)
		{
			QCoreApplication::processEvents();
			QThread::msleep(1);
		}
		return wrapper.isEnabled();
	};

	if (!wrapper.createLedDevice(config) || !waitForEnabled())
	{
		std::cerr << "Initial LED device failed to start\n";
		wrapper.stopDevice();
		return 1;
	}

	for (int i = 0; i < 3; ++i)
	{
		if (!wrapper.createLedDevice(config) || !waitForEnabled() || wrapper.getLedCount() != 1)
		{
			std::cerr << "Replacement LED device failed to start\n";
			wrapper.stopDevice();
			return 1;
		}
		QCoreApplication::processEvents();
		if (!wrapper.isEnabled() || stopped != i + 1)
		{
			std::cerr << "Replacement LED device has incorrect state\n";
			wrapper.stopDevice();
			return 1;
		}
	}
	wrapper.stopDevice();
	QCoreApplication::processEvents();
	if (wrapper.isEnabled() || wrapper.isOn() || stopped != 4)
	{
		std::cerr << "LED device failed to stop cleanly\n";
		return 1;
	}
	wrapper.stopDevice();
	if (stopped != 5)
	{
		std::cerr << "Stopping an already stopped LED device failed\n";
		return 1;
	}
	return 0;
}
