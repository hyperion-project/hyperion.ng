#include <leddevice/LedDeviceWrapper.h>
#include "../libsrc/leddevice/dev_other/LedDeviceFile.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThread>

#include <iostream>

#include <utils/MemoryTracker.h>

// A device that is switched off while it writes, as a write that waits for the device can run an event loop
class SwitchedOffDevice : public LedDeviceFile
{
public:
	explicit SwitchedOffDevice(const QJsonObject& config) : LedDeviceFile(config) {}

	QVector<ColorRgb> writtenValues;
	int writes{ 0 };

protected:
	int write(const QVector<ColorRgb>& ledValues) override
	{
		writtenValues = ledValues;
		++writes;
		if (ledValues.first() != ColorRgb::BLACK)
		{
			switchOff();
		}
		return 0;
	}
};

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

	// A device with a rewrite time is kept black while it is switched off, but not after it was disabled
	QJsonObject rewriteConfig = config;
	rewriteConfig[QStringLiteral("rewriteTime")] = 50;
	auto writtenLines = [&directory]() {
		QCoreApplication::processEvents();
		QFile file(directory.filePath(QStringLiteral("leds.txt")));
		return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed().split('\n') : QByteArrayList();
	};
	auto wait = [](int milliseconds) {
		QElapsedTimer timer;
		timer.start();
		while (timer.elapsed() < milliseconds)
		{
			QCoreApplication::processEvents();
			QThread::msleep(1);
		}
	};

	if (!wrapper.createLedDevice(rewriteConfig) || !waitForEnabled())
	{
		std::cerr << "LED device with a rewrite time failed to start\n";
		wrapper.stopDevice();
		return 1;
	}
	emit wrapper.updateLeds({ColorRgb::RED});
	wait(120);
	const QByteArray redLine = writtenLines().last();
	emit wrapper.switchOff();
	wait(120);
	const QByteArrayList linesOff = writtenLines();
	wait(300);
	const QByteArrayList linesRewritten = writtenLines();
	if (wrapper.isOn() || !wrapper.isEnabled() || linesOff.last() == redLine
		|| linesRewritten.size() < linesOff.size() + 3 || linesRewritten.last() != linesOff.last())
	{
		std::cerr << "Switched off LED device is not kept black\n";
		wrapper.stopDevice();
		return 1;
	}

	QJsonObject switchedOffConfig = rewriteConfig;
	switchedOffConfig[QStringLiteral("output")] = directory.filePath(QStringLiteral("switched-off.txt"));
	SwitchedOffDevice switchedOffDevice(switchedOffConfig);
	switchedOffDevice.start();
	switchedOffDevice.updateLeds({ColorRgb::RED});
	wait(200);
	if (switchedOffDevice.writtenValues != QVector<ColorRgb>{ColorRgb::BLACK} || switchedOffDevice.writes < 4)
	{
		std::cerr << "LED device switched off during a write is not kept black\n";
		wrapper.stopDevice();
		return 1;
	}

	wrapper.handleComponentState(hyperion::COMP_LEDDEVICE, false);
	wait(120);
	const qsizetype linesDisabled = writtenLines().size();
	wait(200);
	if (wrapper.isEnabled() || writtenLines().size() != linesDisabled)
	{
		std::cerr << "Disabled LED device is still written to\n";
		wrapper.stopDevice();
		return 1;
	}
	wrapper.stopDevice();
	return 0;
}
