#include "UsbRgbController.h"

#include "UsbRgbAsrockPolychrome.h"
#include "UsbRgbAsusAura.h"
#include "UsbRgbGigabyteFusion2.h"
#include "UsbRgbMsiMysticLight.h"

#include <QThread>

#include <algorithm>
#include <utility>

namespace
{
// Estimated currents of a WS2812-type LED: standby, and one channel at full level.
constexpr int IdleCurrentMaPerLed = 1;
constexpr int FullChannelCurrentMa = 20;

// How long the controller has to answer a request.
constexpr int ReplyTimeoutMs = 500;
constexpr int MaxDiscardedReports = 64;
constexpr int MaxDiscardedReportSize = 65;

struct ControllerClass
{
	template<typename Controller>
	static constexpr ControllerClass of()
	{
		return {&Controller::supports,
			[](UsbRgbController::Hid& hid, const UsbRgbController::DeviceId& id) -> UsbRgbController* {
				return new Controller(hid, id);
			}};
	}

	bool (*supports)(const UsbRgbController::DeviceId&);
	UsbRgbController* (*create)(UsbRgbController::Hid&, const UsbRgbController::DeviceId&);
};

const ControllerClass ControllerClasses[] = {
	ControllerClass::of<UsbRgbMsiMysticLight>(),
	ControllerClass::of<UsbRgbAsusAura>(),
	ControllerClass::of<UsbRgbGigabyteFusion2>(),
	ControllerClass::of<UsbRgbAsrockPolychrome>(),
};

const ControllerClass* findControllerClass(const UsbRgbController::DeviceId& id)
{
	for (const ControllerClass& controllerClass : ControllerClasses)
	{
		if (controllerClass.supports(id))
		{
			return &controllerClass;
		}
	}
	return nullptr;
}

int channelSum(const ColorRgb& color)
{
	return color.red + color.green + color.blue;
}

int channelSum(const ColorRgbw& color)
{
	return color.red + color.green + color.blue + color.white;
}

uint8_t scaled(uint8_t value, qint64 numerator, qint64 denominator)
{
	return static_cast<uint8_t>(value * numerator / denominator);
}

void scaleColor(ColorRgb& color, qint64 numerator, qint64 denominator)
{
	color.red = scaled(color.red, numerator, denominator);
	color.green = scaled(color.green, numerator, denominator);
	color.blue = scaled(color.blue, numerator, denominator);
}

void scaleColor(ColorRgbw& color, qint64 numerator, qint64 denominator)
{
	color.red = scaled(color.red, numerator, denominator);
	color.green = scaled(color.green, numerator, denominator);
	color.blue = scaled(color.blue, numerator, denominator);
	color.white = scaled(color.white, numerator, denominator);
}

template<typename Color>
void scaleColors(QVector<Color>& colors, int brightness, int currentLimitMa)
{
	qint64 numerator = brightness;
	qint64 denominator = 100;
	if (currentLimitMa > 0)
	{
		qint64 sum = 0;
		for (const Color& color : std::as_const(colors))
		{
			sum += channelSum(color);
		}

		// Black LEDs still draw standby current. A wide budget also handles large external supplies.
		const qint64 channelBudget = (qint64{currentLimitMa} - UsbRgbController::minimumCurrentLimitMa(static_cast<int>(colors.size())))
			* 255 / FullChannelCurrentMa;
		if (sum > 0 && brightness * sum > 100 * channelBudget)
		{
			numerator = qMax(channelBudget, qint64{0});
			denominator = sum;
		}
	}
	if (numerator == denominator)
	{
		return;
	}
	for (Color& color : colors)
	{
		scaleColor(color, numerator, denominator);
	}
}

template<typename Color>
QVector<Color> fitted(const QVector<Color>& colors, int ledCount, const Color& black)
{
	QVector<Color> frame = colors.mid(0, ledCount);
	frame.insert(frame.size(), ledCount - frame.size(), black);
	return frame;
}
}

UsbRgbController::UsbRgbController(Hid& hid, const QString& vendor, int reportGapMs)
	: _hid(hid)
	, _vendor(vendor)
	, _reportGapMs(reportGapMs)
{
	_clock.start();
}

bool UsbRgbController::isSupported(const DeviceId& id)
{
	return findControllerClass(id) != nullptr;
}

UsbRgbController* UsbRgbController::create(const DeviceId& id, Hid& hid)
{
	const ControllerClass* const controllerClass = findControllerClass(id);
	return controllerClass != nullptr ? controllerClass->create(hid, id) : nullptr;
}

bool UsbRgbController::probe()
{
	_headers.clear();
	if (!readInfo())
	{
		return false;
	}
	if (_headers.isEmpty())
	{
		return fail(QStringLiteral("%1 has no addressable header").arg(_board));
	}
	return true;
}

const UsbRgbController::Header* UsbRgbController::findHeader(int number) const
{
	for (const Header& header : _headers)
	{
		if (header.number == number)
		{
			return &header;
		}
	}
	return nullptr;
}

QString UsbRgbController::ledTypeName(LedType ledType)
{
	return ledType == LedType::Rgbw ? QStringLiteral("RGBW") : QStringLiteral("RGB");
}

int UsbRgbController::maxLeds(const Header& header, LedType ledType) const
{
	if (ledType == LedType::Rgb)
	{
		return header.maxLeds;
	}
	// The controller sends the bytes of its RGB LEDs, an RGBW strip takes them 4 at a time.
	return supportsRgbw() ? header.maxLeds * RgbBytes / RgbwBytes : 0;
}

bool UsbRgbController::start(int header, int ledCount, bool restoreLater, LedType ledType)
{
	if (_started)
	{
		return true;
	}

	const Header* const found = findHeader(header);
	if (found == nullptr)
	{
		return fail(QStringLiteral("%1 has no addressable header %2").arg(_board, QString::number(header)));
	}
	const int max = maxLeds(*found, ledType);
	if (max == 0)
	{
		return fail(QStringLiteral("%1 controllers cannot drive RGBW LEDs").arg(_vendor));
	}
	if (ledCount < 1 || ledCount > max)
	{
		return fail(QStringLiteral("%1 takes 1 to %2 %3 LEDs, not %4")
			.arg(found->name, QString::number(max), ledTypeName(ledType), QString::number(ledCount)));
	}
	_header = *found;
	_ledCount = ledCount;
	_ledType = ledType;
	_restoreLater = restoreLater;
	_started = enterDirectMode();
	return _started;
}

bool UsbRgbController::write(const QVector<ColorRgb>& colors)
{
	if (!_started || _ledType != LedType::Rgb)
	{
		return fail(QStringLiteral("Per-LED mode for RGB LEDs is not selected"));
	}
	return sendColors(colors.size() == _ledCount ? colors : fitted(colors, _ledCount, ColorRgb{0, 0, 0}));
}

bool UsbRgbController::write(const QVector<ColorRgbw>& colors)
{
	if (!_started || _ledType != LedType::Rgbw)
	{
		return fail(QStringLiteral("Per-LED mode for RGBW LEDs is not selected"));
	}
	return sendRgbwColors(colors.size() == _ledCount ? colors : fitted(colors, _ledCount, ColorRgbw{0, 0, 0, 0}));
}

bool UsbRgbController::sendRgbwColors(const QVector<ColorRgbw>& /*colors*/)
{
	return fail(QStringLiteral("%1 controllers cannot drive RGBW LEDs").arg(_vendor));
}

bool UsbRgbController::stop()
{
	if (!_started)
	{
		return true;
	}
	_started = false;
	return restore();
}

void UsbRgbController::addHeader(int number, const QString& name, int maxLeds)
{
	_headers.append({number, name, maxLeds});
}

UsbRgbController::Report UsbRgbController::report(int size, std::initializer_list<uint8_t> bytes)
{
	Report report(size, 0);
	std::copy_n(bytes.begin(), qMin(static_cast<int>(bytes.size()), size), report.begin());
	return report;
}

QString UsbRgbController::text(const Report& report, int offset, int maxLength)
{
	QString text;
	for (int i = offset; i < qMin(offset + maxLength, static_cast<int>(report.size())) && report.at(i) != 0; ++i)
	{
		text += QLatin1Char(static_cast<char>(report.at(i)));
	}
	return text;
}

bool UsbRgbController::fail(const QString& message)
{
	_lastError = message;
	return false;
}

void UsbRgbController::pace()
{
	const qint64 waitUs = (_nextReportNs - _clock.nsecsElapsed()) / 1000;
	if (waitUs > 0)
	{
		QThread::usleep(static_cast<unsigned long>(waitUs));
	}
	_nextReportNs = _clock.nsecsElapsed() + qint64{_reportGapMs} * 1000000;
}

void UsbRgbController::delayNextReport(int delayMs)
{
	_nextReportNs = qMax(_nextReportNs, _clock.nsecsElapsed() + qint64{delayMs} * 1000000);
}

bool UsbRgbController::sendFeature(const Report& report, const char* what)
{
	pace();
	if (_hid.sendFeatureReport(report) != report.size())
	{
		return fail(QStringLiteral("Failed to send %1: %2").arg(QLatin1String(what), _hid.error()));
	}
	return true;
}

bool UsbRgbController::getFeature(Report& report, int minLength, const char* what)
{
	pace();
	const uint8_t reportId = report.at(0);
	const int length = _hid.getFeatureReport(report);
	if (length < 0)
	{
		return fail(QStringLiteral("Failed to read %1: %2").arg(QLatin1String(what), _hid.error()));
	}
	if (length < minLength || report.at(0) != reportId)
	{
		return fail(QStringLiteral("Unexpected %1 of %2 bytes").arg(QLatin1String(what), QString::number(length)));
	}
	return true;
}

bool UsbRgbController::sendOutput(const Report& report, const char* what)
{
	pace();
	if (_hid.write(report) != report.size())
	{
		return fail(QStringLiteral("Failed to send %1: %2").arg(QLatin1String(what), _hid.error()));
	}
	return true;
}

void UsbRgbController::discardInput()
{
	Report report(MaxDiscardedReportSize);
	int discarded = 0;
	while (discarded < MaxDiscardedReports && _hid.read(report, 0) > 0)
	{
		++discarded;
	}
}

bool UsbRgbController::exchange(const Report& request, Report& reply, const char* what)
{
	if (!sendOutput(request, what))
	{
		return false;
	}
	const int length = _hid.read(reply, ReplyTimeoutMs);
	if (length < 0)
	{
		return fail(QStringLiteral("Failed to read the reply to %1: %2").arg(QLatin1String(what), _hid.error()));
	}
	if (length == 0)
	{
		return fail(QStringLiteral("No reply to %1").arg(QLatin1String(what)));
	}
	return true;
}

void UsbRgbController::putColors(Report& out, int offset, const QVector<ColorRgb>& colors, int first, int count, ChannelOrder order)
{
	Q_ASSERT(offset + count * RgbBytes <= out.size() && first + count <= colors.size());
	uint8_t* bytes = out.data() + offset;
	for (int i = first; i < first + count; ++i, bytes += RgbBytes)
	{
		const ColorRgb& color = colors.at(i);
		bytes[order.red] = color.red;
		bytes[order.green] = color.green;
		bytes[order.blue] = color.blue;
	}
}

void UsbRgbController::putColors(Report& out, int offset, const QVector<ColorRgbw>& colors, int first, int count, ChannelOrder order)
{
	Q_ASSERT(offset + count * RgbwBytes <= out.size() && first + count <= colors.size());
	uint8_t* bytes = out.data() + offset;
	for (int i = first; i < first + count; ++i, bytes += RgbwBytes)
	{
		const ColorRgbw& color = colors.at(i);
		bytes[order.red] = color.red;
		bytes[order.green] = color.green;
		bytes[order.blue] = color.blue;
		bytes[RgbBytes] = color.white;
	}
}

void UsbRgbController::scale(QVector<ColorRgb>& colors, int brightness, int currentLimitMa)
{
	scaleColors(colors, brightness, currentLimitMa);
}

void UsbRgbController::scale(QVector<ColorRgbw>& colors, int brightness, int currentLimitMa)
{
	scaleColors(colors, brightness, currentLimitMa);
}

int UsbRgbController::minimumCurrentLimitMa(int ledCount)
{
	return ledCount * IdleCurrentMaPerLed;
}

QVector<ColorRgb> UsbRgbController::ruler(int ledCount)
{
	QVector<ColorRgb> colors;
	colors.reserve(qMax(ledCount, 0));
	for (int position = 1; position <= ledCount; ++position)
	{
		if (position % 50 == 0)
		{
			colors.append(ColorRgb{0, 0, 255});
		}
		else if (position % 10 == 0)
		{
			colors.append(ColorRgb{255, 0, 0});
		}
		else
		{
			colors.append(ColorRgb{24, 24, 24});
		}
	}
	return colors;
}
