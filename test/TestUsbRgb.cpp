// The checks must also run in release builds.
#undef NDEBUG
#include <cassert>

#include "../libsrc/leddevice/dev_hid/UsbRgbController.h"
#include "../libsrc/leddevice/dev_hid/UsbRgbMsiMysticLight.h"

#include <QQueue>
#include <QScopedPointer>
#include <QTextStream>

#include <algorithm>
#include <climits>
#include <functional>

// Runs each controller's start/write/stop sequence against a fake HID device and checks the
// reports byte by byte.

namespace
{
using Report = UsbRgbController::Report;
using DeviceId = UsbRgbController::DeviceId;

/// A report of the given size that starts with the given bytes, the rest zero.
Report bytes(int size, std::initializer_list<uint8_t> head)
{
	Report report(size, 0);
	std::copy(head.begin(), head.end(), report.begin());
	return report;
}

/// The given bytes of a text.
void putText(Report& report, int offset, const QByteArray& text)
{
	std::copy(text.begin(), text.end(), report.begin() + offset);
}

/// Records the reports sent and answers requests.
class FakeHid : public UsbRgbController::Hid
{
public:
	struct Sent
	{
		char type; ///< 'F' for a feature report, 'O' for an output report
		Report data;
	};

	QVector<Sent> sent;
	/// Returns the feature report to read, given the last feature report sent.
	std::function<Report(const Report& lastFeature)> featureReply;
	/// Returns the input report in reply to an output report, or an empty one for none.
	std::function<Report(const Report& output)> inputReply;

	int sendFeatureReport(const Report& report) override
	{
		sent.append({'F', report});
		_lastFeature = report;
		return static_cast<int>(report.size());
	}

	int getFeatureReport(Report& report) override
	{
		return featureReply ? copyTo(report, featureReply(_lastFeature)) : -1;
	}

	int write(const Report& report) override
	{
		sent.append({'O', report});
		if (inputReply)
		{
			const Report reply = inputReply(report);
			if (!reply.isEmpty())
			{
				_input.enqueue(reply);
			}
		}
		return static_cast<int>(report.size());
	}

	int read(Report& report, int /*timeoutMs*/) override
	{
		return _input.isEmpty() ? 0 : copyTo(report, _input.dequeue());
	}

	QString error() override { return QStringLiteral("fake error"); }

	/// Returns the reports sent since the last call.
	QVector<Sent> take()
	{
		QVector<Sent> result;
		result.swap(sent);
		return result;
	}

private:
	/// Copies as much of reply as fits into report, as hidapi does.
	static int copyTo(Report& report, const Report& reply)
	{
		const int count = static_cast<int>(qMin(report.size(), reply.size()));
		std::copy_n(reply.constBegin(), count, report.begin());
		return count;
	}

	Report _lastFeature;
	QQueue<Report> _input;
};

DeviceId deviceId(uint16_t vendorId, uint16_t productId, uint16_t usagePage = 0, uint16_t usage = 0, const QString& serial = {})
{
	DeviceId id;
	id.vendorId = vendorId;
	id.productId = productId;
	id.usagePage = usagePage;
	id.usage = usage;
	id.serialNumber = serial;
	return id;
}

QVector<ColorRgb> colorRamp(int count)
{
	QVector<ColorRgb> colors;
	for (int i = 0; i < count; ++i)
	{
		colors.append(ColorRgb{static_cast<uint8_t>(i), static_cast<uint8_t>(i + 100), static_cast<uint8_t>(i + 200)});
	}
	return colors;
}

QVector<ColorRgbw> rgbwRamp(int count)
{
	QVector<ColorRgbw> colors;
	for (int i = 0; i < count; ++i)
	{
		colors.append(ColorRgbw{static_cast<uint8_t>(i), static_cast<uint8_t>(i + 100), static_cast<uint8_t>(i + 200),
			static_cast<uint8_t>(i + 50)});
	}
	return colors;
}

int channelSum(const QVector<ColorRgb>& colors)
{
	int sum = 0;
	for (const ColorRgb& color : colors)
	{
		sum += color.red + color.green + color.blue;
	}
	return sum;
}

int channelSum(const QVector<ColorRgbw>& colors)
{
	int sum = 0;
	for (const ColorRgbw& color : colors)
	{
		sum += color.red + color.green + color.blue + color.white;
	}
	return sum;
}

void checkScaling()
{
	const QVector<ColorRgb> white(150, ColorRgb{255, 255, 255});
	auto scaled = [&white](int brightness, int currentLimitMa) {
		QVector<ColorRgb> colors = white;
		UsbRgbController::scale(colors, brightness, currentLimitMa);
		return colors;
	};

	const auto limited = scaled(80, 2500);
	assert(limited.front().red == 66 && limited.back().blue == 66);
	assert(channelSum(limited) * 20 <= (2500 - UsbRgbController::minimumCurrentLimitMa(150)) * 255);
	assert(scaled(80, 6000).front().red == 165);
	assert(scaled(80, 0).front().red == 204);
	assert(scaled(80, INT_MAX).front().red == 204);
	assert(scaled(0, 2500).front().red == 0);
	assert(scaled(80, 150).front().red == 0); // Only the standby current fits.
	assert(scaled(100, 0).front().red == 255);

	QVector<ColorRgb> colors{{200, 150, 100}};
	UsbRgbController::scale(colors, 80, 2500);
	assert(colors[0].red == 160 && colors[0].green == 120 && colors[0].blue == 80);

	// The white LEDs of an RGBW strip count for the current as well.
	const QVector<ColorRgbw> rgbwWhite(150, ColorRgbw{255, 255, 255, 255});
	QVector<ColorRgbw> rgbw = rgbwWhite;
	UsbRgbController::scale(rgbw, 80, 2500);
	assert(rgbw.front().red == 49 && rgbw.back().white == 49);
	assert(channelSum(rgbw) * 20 <= (2500 - UsbRgbController::minimumCurrentLimitMa(150)) * 255);
	rgbw = rgbwWhite;
	UsbRgbController::scale(rgbw, 80, 0);
	assert(rgbw.front().red == 204 && rgbw.front().white == 204);

	const auto ruler = UsbRgbController::ruler(200);
	assert(ruler.size() == 200);
	assert(ruler[8].red == 24 && ruler[8].green == 24 && ruler[8].blue == 24);
	assert(ruler[9].red == 255 && ruler[9].green == 0 && ruler[9].blue == 0);
	assert(ruler[49].red == 0 && ruler[49].blue == 255 && ruler[199].blue == 255);
	// All 200 positions stay below the default current limit.
	QVector<ColorRgb> rulerScaled = ruler;
	UsbRgbController::scale(rulerScaled, 80, 2500);
	assert(rulerScaled[0].red == 19 && rulerScaled[9].red == 204 && rulerScaled[199].blue == 204);
}

void checkMsi()
{
	assert(UsbRgbMsiMysticLight::boardId(0x1462, 0x7D90, QString()) == 0x7D90);
	assert(UsbRgbMsiMysticLight::boardId(0x0DB0, 0x0076, QStringLiteral("7E12A1B2C3D4")) == 0x7E12);
	assert(UsbRgbMsiMysticLight::boardId(0x0DB0, 0x0076, QStringLiteral("7e12a1b2c3d4")) == 0x7E12);
	assert(UsbRgbMsiMysticLight::boardId(0x0DB0, 0x0076, QStringLiteral("7e1")) == 0);
	assert(UsbRgbMsiMysticLight::boardId(0x0DB0, 0x0076, QStringLiteral("7G12A1B2C3D4")) == 0);
	assert(UsbRgbMsiMysticLight::boardId(0x0DB0, 0x0076, QStringLiteral("+7E1A1B2C3D4")) == 0);
	assert(UsbRgbMsiMysticLight::boardId(0x0DB0, 0x0077, QStringLiteral("7E12A1B2C3D4")) == 0);
	assert(UsbRgbMsiMysticLight::boardId(0x046D, 0xC534, QString()) == 0);

	assert(UsbRgbController::isSupported(deviceId(0x1462, 0x7D90, 0x0001, 0x0000)));
	assert(UsbRgbController::isSupported(deviceId(0x0DB0, 0x0076, 0x0000, 0x0000, QStringLiteral("7D9022120204"))));
	assert(!UsbRgbController::isSupported(deviceId(0x1462, 0x7D90, 0xFF00, 0x0001)));
	assert(!UsbRgbController::isSupported(deviceId(0x1462, 0x7B93))); // Zone-based only
	// The libusb backend reads no serial number without access: the discovery names that problem.
	assert(UsbRgbController::isSupported(deviceId(0x0DB0, 0x0076)));
	assert(!UsbRgbController::isSupported(deviceId(0x0DB0, 0x0076, 0x0000, 0x0000, QStringLiteral("1234A1B2C3D4"))));

	Report settings(185, 0xff);
	settings[0] = 0x52;
	FakeHid hid;
	hid.featureReply = [&settings](const Report&) { return settings; };

	{
		const QScopedPointer<UsbRgbController> controller(UsbRgbController::create(deviceId(0x1462, 0x7C67, 0x0001), hid));
		assert(controller->probe() && controller->headers().size() == 1);
		assert(controller->findHeader(2) == nullptr);
		// Mystic Light cannot drive RGBW strips.
		assert(!controller->supportsRgbw() && controller->maxLeds(controller->headers()[0], UsbRgbController::LedType::Rgbw) == 0);
		assert(!controller->start(1, 10, true, UsbRgbController::LedType::Rgbw) && !controller->isStarted());
		assert(controller->lastError().contains("cannot drive RGBW"));
	}
	{
		const QScopedPointer<UsbRgbController> unknown(UsbRgbController::create(deviceId(0x0DB0, 0x0076), hid));
		assert(unknown->vendor() == QLatin1String("MSI") && !unknown->probe());
		assert(unknown->lastError() == QLatin1String("Not the Mystic Light controller of a supported board"));
		assert(hid.take().isEmpty());
	}

	const QScopedPointer<UsbRgbController> controller(UsbRgbController::create(deviceId(0x0DB0, 0x0076, 0x0001, 0, QStringLiteral("7D9022120204")), hid));
	assert(controller->vendor() == "MSI");
	assert(controller->probe() && controller->board() == "MS-7D90");
	assert(controller->headers().size() == 2);
	assert(controller->headers()[0].name == "JRAINBOW1 / JARGB_V2_1" && controller->headers()[0].maxLeds == 200);
	assert(controller->headers()[1].number == 2 && controller->headers()[1].maxLeds == 240);
	assert(!controller->start(3, 10) && !controller->start(1, 201) && !controller->start(1, 0));
	assert(!controller->write(colorRamp(1)));

	assert(controller->start(1, 150));
	auto sent = hid.take();
	assert(sent.size() == 2 && sent[0].type == 'F' && sent[0].data.size() == 185);
	const Report& direct = sent[0].data;
	assert(direct[31] == 0x25 && direct[35] == 0x29 && direct[39] == 0x80 && direct[41] == 200);
	assert(direct[42] == 0xff && direct[74] == 0x25 && direct[82] == 0xf1 && direct.last() == 0);
	assert(sent[1].data == bytes(725, {0x53, 0x25, 0x04, 0x00, 0x00}));
	assert(controller->start(1, 150) && hid.take().empty()); // Started already

	assert(controller->write({{200, 150, 100}, {1, 2, 3}}));
	sent = hid.take();
	assert(sent.size() == 1 && sent[0].data == bytes(725, {0x53, 0x25, 0x04, 0x00, 0x00, 200, 150, 100, 1, 2, 3}));

	assert(controller->stop());
	sent = hid.take();
	Report saved = settings;
	saved.last() = 0;
	assert(sent.size() == 2 && sent[0].data == bytes(725, {0x53, 0x25, 0x04, 0x00, 0x00}) && sent[1].data == saved);
	assert(controller->stop() && hid.take().empty());

	settings[82] = 0x07; // On-board zone with both ARGB headers synchronized.
	assert(controller->start(2, 240));
	sent = hid.take();
	assert(sent[0].data[42] == 0x25 && sent[0].data[52] == 240 && sent[0].data[31] == 0xff && sent[0].data[82] == 0x81);
	assert(sent[1].data[3] == 0x01);
}

void checkAsus()
{
	assert(UsbRgbController::isSupported(deviceId(0x0B05, 0x18F3)));
	assert(UsbRgbController::isSupported(deviceId(0x0B05, 0x19AF, 0xFF72, 0x00A1)));
	assert(!UsbRgbController::isSupported(deviceId(0x0B05, 0x19AF, 0x0001, 0x0006)));
	assert(!UsbRgbController::isSupported(deviceId(0x0B05, 0x1867))); // Addressable controller, no motherboard

	QByteArray firmware = "AULA3-6K75-0207";
	uint8_t headerCount = 3;
	uint8_t mainboardLeds = 6;
	// Types of the effect channels the controller describes, none for a controller that does not answer.
	QVector<uint8_t> channelTypes;
	uint8_t selectedChannel = 0;
	// Whether the controller also answers the channel selection, which the description request must skip.
	bool answerSelection = false;
	FakeHid hid;
	hid.inputReply = [&](const Report& output) {
		Report reply = bytes(65, {0xEC});
		if (output[1] == 0x82)
		{
			reply[1] = 0x02;
			putText(reply, 2, firmware);
		}
		else if (output[1] == 0xB0)
		{
			reply[1] = 0x30;
			reply[4 + 0x02] = headerCount;
			reply[4 + 0x1B] = mainboardLeds;
		}
		else if (output[1] == 0x31)
		{
			selectedChannel = output[2];
			if (!answerSelection)
			{
				return Report{};
			}
			reply[1] = 0x31;
			reply[2] = selectedChannel;
		}
		else if (output[1] == 0xB1 && !channelTypes.isEmpty())
		{
			reply[1] = 0x31;
			reply[2] = selectedChannel;
			reply[3] = selectedChannel < channelTypes.size() ? channelTypes.at(selectedChannel) : 0;
		}
		else
		{
			return Report{};
		}
		return reply;
	};

	const QScopedPointer<UsbRgbController> controller(UsbRgbController::create(deviceId(0x0B05, 0x18F3), hid));
	assert(controller->vendor() == "ASUS");
	assert(controller->probe() && controller->board() == "AULA3-6K75-0207");
	assert(controller->headers().size() == 3 && controller->headers()[2].number == 3 && controller->headers()[2].maxLeds == 500);
	hid.take();

	// The LED output is switched on, five times as liquidctl does, then the header goes into direct mode.
	constexpr int switchOn = 2 * 5;
	assert(controller->start(2, 30));
	auto sent = hid.take();
	assert(sent.size() == switchOn + 2 && sent[0].type == 'O');
	for (int i = 0; i < switchOn; i += 2)
	{
		assert(sent[i].data == bytes(65, {0xEC, 0x38, 0x01, 0x01}) && sent[i + 1].data == bytes(65, {0xEC, 0x38, 0x00, 0x01}));
	}
	assert(sent[switchOn].data == bytes(65, {0xEC, 0x52, 0x53, 0x00, 0x01}));
	assert(sent[switchOn + 1].data == bytes(65, {0xEC, 0x35, 0x02, 0x00, 0x00, 0xFF}));

	const auto colors = colorRamp(30);
	assert(controller->write(colors));
	sent = hid.take();
	assert(sent.size() == 2);
	assert(sent[0].data.mid(0, 8) == bytes(8, {0xEC, 0x40, 0x01, 0x00, 20, 0, 100, 200}));
	assert(sent[0].data[5 + 19 * 3] == 19 && sent[0].data[64] == 219); // 20 LEDs fill the report.
	assert(sent[1].data.mid(0, 8) == bytes(8, {0xEC, 0x40, 0x81, 20, 10, 20, 120, 220}));

	assert(controller->stop());
	sent = hid.take();
	assert(sent.size() == 2 && sent[1].data == bytes(65, {0xEC, 0x40, 0x81, 20, 10}));

	// Offsets above 255 carry a flag.
	assert(controller->start(1, 300) && controller->write(colorRamp(300)));
	sent = hid.take();
	assert(sent.size() == switchOn + 2 + 15);
	sent.remove(0, switchOn + 2);
	assert(sent[12].data[2] == 0x00 && sent[12].data[3] == 240);
	assert(sent[13].data[2] == 0x10 && sent[13].data[3] == 4);
	assert(sent[14].data[2] == 0x90 && sent[14].data[3] == 24 && sent[14].data[4] == 20);

	// AULA3-AR32 counts the addressable headers first.
	firmware = "AULA3-AR32-0218";
	const QScopedPointer<UsbRgbController> ar32(UsbRgbController::create(deviceId(0x0B05, 0x19AF, 0xFF72, 0x00A1), hid));
	assert(ar32->probe() && ar32->start(2, 10));
	assert(hid.take().last().data == bytes(65, {0xEC, 0x35, 0x01, 0x00, 0x00, 0xFF}));

	// The effect channels the controller describes win over the guess. ROG STRIX B550-F GAMING,
	// AULA3-AR42-0222: five on-board channels, then its only addressable header.
	firmware = "AULA3-AR42-0222";
	headerCount = 1;
	mainboardLeds = 5;
	channelTypes = {0x10, 0x10, 0x10, 0x10, 0x10, 0x20};
	const QScopedPointer<UsbRgbController> ar42(UsbRgbController::create(deviceId(0x0B05, 0x1939), hid));
	assert(ar42->probe() && ar42->headers().size() == 1);
	sent = hid.take();
	assert(sent.size() == 2 + 7 * 2); // Channels 0 to 5, then the end of the list.
	assert(sent[2].data == bytes(65, {0xEC, 0x31, 0x00}) && sent[3].data == bytes(65, {0xEC, 0xB1}));
	assert(sent[2 + 6 * 2].data == bytes(65, {0xEC, 0x31, 0x06}));
	assert(ar42->start(1, 19));
	assert(hid.take().last().data == bytes(65, {0xEC, 0x35, 0x05, 0x00, 0x00, 0xFF}));
	assert(ar42->write(colorRamp(19)) && hid.take().first().data.mid(0, 5) == bytes(5, {0xEC, 0x40, 0x80, 0, 19}));

	// ROG STRIX B760-F GAMING WIFI, AULA3-AR32-0304 (OpenRGB MR 3971): three on-board channels,
	// then headers 1 to 3, unlike the AR32 guess.
	firmware = "AULA3-AR32-0304";
	headerCount = 3;
	mainboardLeds = 6;
	channelTypes = {0x10, 0x10, 0x10, 0x20, 0x21, 0x22};
	const QScopedPointer<UsbRgbController> b760(UsbRgbController::create(deviceId(0x0B05, 0x19AF, 0xFF72, 0x00A1), hid));
	assert(b760->probe() && b760->start(2, 10));
	assert(hid.take().last().data == bytes(65, {0xEC, 0x35, 0x04, 0x00, 0x00, 0xFF}));

	// A reply to the channel selection waits in the input when the description is requested.
	answerSelection = true;
	const QScopedPointer<UsbRgbController> answering(UsbRgbController::create(deviceId(0x0B05, 0x19AF, 0xFF72, 0x00A1), hid));
	assert(answering->probe() && answering->start(2, 10));
	assert(hid.take().last().data == bytes(65, {0xEC, 0x35, 0x04, 0x00, 0x00, 0xFF}));
	answerSelection = false;

	// A description that misses a header keeps the guess.
	channelTypes = {0x10, 0x20, 0x21};
	const QScopedPointer<UsbRgbController> partial(UsbRgbController::create(deviceId(0x0B05, 0x19AF, 0xFF72, 0x00A1), hid));
	assert(partial->probe() && partial->start(2, 10));
	assert(hid.take().last().data == bytes(65, {0xEC, 0x35, 0x01, 0x00, 0x00, 0xFF}));
}

void checkGigabyte()
{
	assert(UsbRgbController::isSupported(deviceId(0x048D, 0x5702, 0xFF89, 0x00CC)));
	assert(!UsbRgbController::isSupported(deviceId(0x048D, 0x5702, 0x0001, 0x0006)));
	assert(!UsbRgbController::isSupported(deviceId(0x048D, 0x1234, 0xFF89, 0x00CC)));
	// The first of its two collections is not the RGB one; the libusb backend lists no usage.
	assert(!UsbRgbController::isSupported(deviceId(0x048D, 0x5702, 0xFF89, 0x0010)));
	assert(UsbRgbController::isSupported(deviceId(0x048D, 0x5702)));

	Report info = bytes(64, {0xCC});
	info[8] = 0x22;   // D_LED1 and D_LED2 set to 256 LEDs
	info[9] = 0x44;
	info[11] = 0x02;  // Lamp array supported
	const QByteArray product = "IT5702-GIGABYTE V1.0.10.0";
	putText(info, 12, product);
	info[44] = 0x02;  // D_LED1 GRB: blue at 2, green at 0, red at 1
	info[46] = 0x01;
	info[48] = 0x02;  // D_LED2 RGB: blue at 2, green at 1, red at 0
	info[49] = 0x01;
	Report calibration = bytes(64, {0xCC});
	calibration[4] = 0x00; // D_LED3 BGR: blue at 0, green at 1, red at 2
	calibration[5] = 0x01;
	calibration[6] = 0x02;
	calibration[11] = 0x01; // D_LED4 invalid: reserved byte set

	FakeHid hid;
	hid.featureReply = [&](const Report& lastFeature) { return lastFeature[1] == 0x61 ? calibration : info; };

	const QScopedPointer<UsbRgbController> controller(UsbRgbController::create(deviceId(0x048D, 0x5702, 0xFF89, 0x00CC), hid));
	assert(controller->vendor() == "Gigabyte");
	assert(controller->probe() && controller->board() == QLatin1String(product));
	assert(controller->headers().size() == 2 && controller->headers()[1].name == "D_LED2" && controller->headers()[1].maxLeds == 1024);
	auto sent = hid.take();
	assert(sent.size() == 1 && sent[0].data == bytes(64, {0xCC, 0x60}));

	assert(controller->start(2, 40));
	sent = hid.take();
	assert(sent.size() == 3 && sent[0].type == 'F');
	assert(sent[0].data == bytes(64, {0xCC, 0x48, 0x00}));
	assert(sent[1].data == bytes(64, {0xCC, 0x34, 0x12, 0x44, 0x00}));
	assert(sent[2].data == bytes(64, {0xCC, 0x32, 0x02}));

	assert(controller->write(colorRamp(40)));
	sent = hid.take();
	assert(sent.size() == 3);
	assert(sent[0].data.mid(0, 8) == bytes(8, {0xCC, 0x59, 0, 0, 57, 0, 100, 200}));
	assert(sent[1].data.mid(0, 8) == bytes(8, {0xCC, 0x59, 57, 0, 57, 19, 119, 219}));
	assert(sent[2].data == bytes(64, {0xCC, 0x59, 114, 0, 6, 38, 138, 238, 39, 139, 239}));

	assert(controller->stop());
	sent = hid.take();
	assert(sent.size() == 3);
	assert(sent[0].data == bytes(64, {0xCC, 0x32, 0x00}));
	assert(sent[1].data == bytes(64, {0xCC, 0x34, 0x22, 0x44, 0x00}));
	assert(sent[2].data == bytes(64, {0xCC, 0x28, 0xFF, 0x00}));

	// GRB on D_LED1, and offsets above 255 bytes take two bytes.
	assert(controller->start(1, 300) && controller->write(colorRamp(300)));
	sent = hid.take();
	assert(sent.size() == 3 + 16 && sent[1].data == bytes(64, {0xCC, 0x34, 0x23, 0x44, 0x00}));
	const Report& first = sent[3].data;
	assert(first[1] == 0x58 && first[5] == 100 && first[6] == 0 && first[7] == 200);
	const Report& last = sent.last().data;
	assert(last[2] == (855 & 0xFF) && last[3] == (855 >> 8) && last[4] == 45);

	// Without a later restore the effect of the header ends: static black in register 0x26 of D_LED2.
	assert(controller->stop());
	hid.take();
	assert(controller->start(2, 40, false));
	sent = hid.take();
	assert(sent.size() == 5 && sent[0].data == bytes(64, {0xCC, 0x48, 0x00}));
	assert(sent[1].data == bytes(64, {0xCC, 0x26, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0xFF}));
	assert(sent[2].data == bytes(64, {0xCC, 0x28, 0xFF, 0x00}));
	assert(sent[3].data == bytes(64, {0xCC, 0x34, 0x12, 0x44, 0x00}));
	assert(sent[4].data == bytes(64, {0xCC, 0x32, 0x02}));

	// RGBW: 4 bytes per LED, white after the colors in the header's order. 50 LEDs take 200
	// bytes, 67 RGB LEDs of the controller, so the LED count setting is 256.
	assert(controller->stop());
	hid.take();
	assert(controller->supportsRgbw() && controller->maxLeds(controller->headers()[1], UsbRgbController::LedType::Rgbw) == 768);
	assert(!controller->start(2, 769, true, UsbRgbController::LedType::Rgbw) && controller->lastError().contains("768 RGBW"));
	assert(controller->start(2, 50, true, UsbRgbController::LedType::Rgbw));
	sent = hid.take();
	assert(sent.size() == 3 && sent[1].data == bytes(64, {0xCC, 0x34, 0x22, 0x44, 0x00}));
	assert(!controller->write(colorRamp(50)) && hid.take().isEmpty());
	assert(controller->write(rgbwRamp(50)));
	sent = hid.take();
	assert(sent.size() == 4);
	assert(sent[0].data.mid(0, 10) == bytes(10, {0xCC, 0x59, 0, 0, 57, 0, 100, 200, 50, 1}));
	// Byte 57 is the green value of LED 14.
	assert(sent[1].data.mid(0, 9) == bytes(9, {0xCC, 0x59, 57, 0, 57, 114, 214, 64, 15}));
	// The last packet starts with the white value of LED 42 and ends with one byte of padding.
	const Report& lastRgbw = sent[3].data;
	assert(lastRgbw.mid(0, 10) == bytes(10, {0xCC, 0x59, 171, 0, 30, 92, 43, 143, 243, 93}));
	assert(lastRgbw[5 + 28] == 99 && lastRgbw[5 + 29] == 0);

	// IT5711: four headers, with the calibration of D_LED3 and D_LED4 from a second report.
	info[11] = 0;
	const QScopedPointer<UsbRgbController> it5711(UsbRgbController::create(deviceId(0x048D, 0x5711, 0xFF89, 0x00CC), hid));
	assert(it5711->probe() && it5711->headers().size() == 4 && it5711->headers()[3].name == "D_LED4");
	hid.take();
	assert(it5711->start(3, 10) && it5711->write(colorRamp(10)));
	sent = hid.take();
	assert(sent.size() == 3 && sent[0].data == bytes(64, {0xCC, 0x34, 0x22, 0x40, 0x00}));
	assert(sent[1].data == bytes(64, {0xCC, 0x32, 0x08}));
	assert(sent[2].data[1] == 0x62 && sent[2].data[5] == 200 && sent[2].data[6] == 100 && sent[2].data[7] == 0);
	assert(it5711->stop() && hid.take().last().data == bytes(64, {0xCC, 0x28, 0xFF, 0x07}));
	assert(it5711->start(4, 10) && it5711->write(colorRamp(10)));
	sent = hid.take();
	assert(sent.last().data[1] == 0x63 && sent.last().data[5] == 100 && sent.last().data[6] == 0); // GRB fallback
	// D_LED4 has its effect in register 0x90, as LED 8.
	assert(it5711->stop());
	hid.take();
	assert(it5711->start(4, 10, false));
	sent = hid.take();
	assert(sent.size() == 4 && sent[0].data == bytes(64, {0xCC, 0x90, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0xFF}));
	assert(sent[1].data == bytes(64, {0xCC, 0x28, 0xFF, 0x07}));
}

/// Replies of a Polychrome USB controller, at first those of a real board.
struct AsrockBoard
{
	Report zoneSizes{1, 1, 80, 80, 5, 7, 13, 80};
	uint8_t rgSwap = 0xDD;
	uint8_t presentZones = 0x8D; // RGB1, ARGB1, ARGB2, ARGB3/audio
	Report zone{0x0E, 0x00, 0x00, 0xFF, 0x80, 0xFF, 0x00}; // Rainbow, the last byte synchronizes all zones

	Report reply(const Report& output)
	{
		Report reply(64, 0);
		reply[3] = output[3];
		Report values;
		if (output[1] == 0x14)
		{
			values = output[3] == 0x02 ? zoneSizes : Report{output[3] == 0x03 ? rgSwap : presentZones};
		}
		else if (output[1] == 0x15 && output[3] == 0x03)
		{
			rgSwap = output[4];
		}
		else if (output[1] == 0x11)
		{
			values = zone;
		}
		else if (output[1] == 0x10 && output[3] != 0xFF)
		{
			// The request that ends the synchronization changes nothing else.
			const bool endsSync = zone[6] == 1 && output[10] == 0;
			zone = endsSync ? zone : output.mid(4, 7);
			zone[6] = output[10];
		}
		std::copy(values.begin(), values.end(), reply.begin() + 4);
		return reply;
	}
};

void checkAsrock()
{
	assert(UsbRgbController::isSupported(deviceId(0x26CE, 0x01A2)));
	assert(!UsbRgbController::isSupported(deviceId(0x26CE, 0x01A3)));

	AsrockBoard board;
	FakeHid hid;
	hid.inputReply = [&board](const Report& output) { return board.reply(output); };

	DeviceId id = deviceId(0x26CE, 0x01A2);
	id.product = QStringLiteral("LED Controller");
	QScopedPointer<UsbRgbController> controller(UsbRgbController::create(id, hid));
	assert(controller->vendor() == "ASRock");
	assert(controller->probe() && controller->board() == "LED Controller");
	assert(controller->headers().size() == 3);
	assert(controller->headers()[0].number == 1 && controller->headers()[1].number == 2 && controller->headers()[2].number == 3);
	assert(controller->headers()[2].name == "Addressable header 3 / Audio" && controller->headers()[2].maxLeds == 100);
	auto sent = hid.take();
	assert(sent.size() == 3 && sent[0].type == 'O' && sent[0].data == bytes(65, {0x00, 0x14, 0x00, 0x02}));

	const Report readZone = bytes(65, {0x00, 0x11, 0x00, 0x02});
	const Report directMode = bytes(65, {0x00, 0x10, 0x00, 0x02, 0x0F, 0, 0, 0, 0xE0, 0xFF, 0});
	assert(controller->start(1, 40));
	sent = hid.take();
	assert(sent.size() == 5);
	assert(sent[0].data == readZone);
	assert(sent[1].data == bytes(65, {0x00, 0x15, 0x00, 0x02, 1, 1, 40, 80, 5, 7, 13, 80}));
	assert(sent[2].data == bytes(65, {0x00, 0x15, 0x00, 0x03, 0xD9}));
	assert(sent[3].data == directMode && sent[4].data == readZone);

	// All present zones in one stream: RGB1 comes first, padded to 8 + 1 + 3 * 100 LEDs. The strip
	// gets the bytes as sent, GRB, although RGSWAP was on.
	assert(controller->write(colorRamp(40)));
	sent = hid.take();
	assert(sent.size() == 1 + (309 * 3 - 54 + 56) / 57);
	const Report& first = sent[0].data;
	assert(first.size() == 65 && first[4] == 0xE3 && first[7] == 0xFF && first[64] == 0x65);
	assert(first[9] == 0 && first[11] == 0 && first[12] == 100 && first[13] == 0 && first[14] == 200);
	const Report& second = sent[1].data;
	assert(second[4] == 0xE4 && second[64] == 0x65 && second[5] == 117 && second[6] == 17 && second[7] == 217);

	assert(controller->stop());
	sent = hid.take();
	assert(sent.size() == 4);
	assert(sent[0].data == bytes(65, {0x00, 0x15, 0x00, 0x02, 1, 1, 80, 80, 5, 7, 13, 80}));
	assert(sent[1].data == bytes(65, {0x00, 0x15, 0x00, 0x03, 0xDD}));
	assert(sent[2].data == bytes(65, {0x00, 0x10, 0x00, 0x02, 0x0E, 0x00, 0x00, 0xFF, 0x80, 0xFF, 0}));
	assert(sent[3].data == readZone);

	// While all zones are synchronized, the first request only ends that.
	board.zone = {0x04, 0x10, 0x20, 0x30, 0xE0, 0x90, 0x01};
	assert(controller->start(1, 40));
	sent = hid.take();
	assert(sent.size() == 7 && sent[3].data == directMode && sent[5].data == directMode && board.zone[0] == 0x0F);
	assert(controller->stop());
	assert(hid.take().size() == 4 && board.zone == Report({0x04, 0x10, 0x20, 0x30, 0xE0, 0x90, 0x01}));

	// RGB1, RGB2, ARGB1, ARGB2 (unavailable), PCH, IO cover, PCB (not present), ARGB3/audio
	board = AsrockBoard();
	board.zoneSizes = {1, 1, 32, 0x1E, 1, 1, 1, 50};
	board.presentZones = 0xBF;
	controller.reset(UsbRgbController::create(id, hid));
	assert(controller->probe() && controller->headers().size() == 2);
	assert(controller->headers()[0].number == 1 && controller->headers()[1].number == 3);
	assert(!controller->start(2, 10));

	// The audio header follows all other zones.
	assert(controller->start(3, 5));
	hid.take();
	assert(controller->write(colorRamp(5)));
	sent = hid.take();
	const int offset = (1 + 1 + 32 + 1 + 1) * 3;
	const Report& chunk = sent[1].data;
	assert(chunk[5 + offset - 54] == 100 && chunk[5 + offset - 54 + 1] == 0 && chunk[5 + offset - 54 + 2] == 200);

	// A size of 30 would read back as an unavailable zone.
	assert(controller->stop());
	hid.take();
	assert(controller->start(1, 30));
	assert(hid.take()[1].data == bytes(65, {0x00, 0x15, 0x00, 0x02, 1, 1, 31, 0x1E, 1, 1, 1, 50}));

	// A missing reply is an error.
	hid.inputReply = nullptr;
	assert(!controller->write(colorRamp(5)) && controller->lastError() == "No reply to Polychrome colors");
}
}

int main()
{
	checkScaling();
	checkMsi();
	checkAsus();
	checkGigabyte();
	checkAsrock();
	QTextStream(stdout) << "All USB RGB controller checks passed\n";
	return 0;
}
