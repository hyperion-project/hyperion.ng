#include "UsbRgbGigabyteFusion2.h"

#include <algorithm>

namespace
{
constexpr uint16_t VendorId = 0x048D;
const QVector<uint16_t> ProductIds{0x8297, 0x5702, 0x8950, 0x5711};
constexpr uint16_t ProductIdIT5711 = 0x5711;
constexpr uint16_t UsagePage = 0xFF89;
constexpr uint16_t Usage = 0x00CC;

constexpr int ReportSize = 64;
constexpr uint8_t ReportId = 0xCC;

constexpr uint8_t ApplyEffects = 0x28;
constexpr uint8_t DisableBuiltinEffects = 0x32;
constexpr uint8_t SetLedCounts = 0x34;
constexpr uint8_t EnableLampArray = 0x48;
constexpr uint8_t ReadInfo = 0x60;
constexpr uint8_t ReadCalibration = 0x61;

constexpr uint8_t LampArraySupported = 0x02;
constexpr uint8_t StaticEffect = 0x01;
// The effect of D_LED1 is LED 5 of the effect registers, the next headers follow (OpenRGB's HDR_D_LED1).
constexpr int FirstHeaderEffectLed = 5;
constexpr int LedsPerPacket = 19;
constexpr int ColorOffset = 5;
// The controller needs time to switch the built-in effects, as OpenRGB notes.
constexpr int EffectSwitchTimeMs = 50;

// Offsets in the information report.
constexpr int SupportFlagsOffset = 11;
constexpr int LedCountsOffset = 8;
constexpr int LedCountsSize = 3;
constexpr int ProductOffset = 12;
constexpr int ProductSize = 28;
constexpr int Calibration0Offset = 44;
constexpr int Calibration2Offset = 4; // In the IT5711 calibration report.

// The LED count setting goes up to 1024. Boards with ARGB_V2 headers may drive fewer.
constexpr int MaxLeds = 1024;

struct HeaderInfo
{
	const char* name;
	uint8_t colorReport;   ///< Second byte of the color packets
	uint8_t effectBit;     ///< Bit of the header for the built-in effect switch
};
constexpr HeaderInfo Headers[] = {
	{"D_LED1", 0x58, 0x01},
	{"D_LED2", 0x59, 0x02},
	{"D_LED3", 0x62, 0x08},
	{"D_LED4", 0x63, 0x10},
};

uint8_t ledCountCode(int ledCount)
{
	constexpr int Limits[] = {32, 64, 256, 512};
	uint8_t code = 0;
	for (const int limit : Limits)
	{
		if (ledCount <= limit)
		{
			break;
		}
		++code;
	}
	return code;
}

uint32_t readUint32(const UsbRgbController::Report& report, int offset)
{
	return report.at(offset) | report.at(offset + 1) << 8 | report.at(offset + 2) << 16 | static_cast<uint32_t>(report.at(offset + 3)) << 24;
}
}

UsbRgbGigabyteFusion2::UsbRgbGigabyteFusion2(Hid& hid, const DeviceId& id)
	: UsbRgbController(hid, QStringLiteral("Gigabyte"))
	, _productId(id.productId)
{
}

bool UsbRgbGigabyteFusion2::supports(const DeviceId& id)
{
	return id.vendorId == VendorId && ProductIds.contains(id.productId) &&
		(id.usagePage == 0 || (id.usagePage == UsagePage && id.usage == Usage));
}

bool UsbRgbGigabyteFusion2::command(std::initializer_list<uint8_t> bytes, const char* what)
{
	Report packet = report(ReportSize, {ReportId});
	std::copy(bytes.begin(), bytes.end(), packet.begin() + 1);
	return sendFeature(packet, what);
}

bool UsbRgbGigabyteFusion2::readReport(uint8_t command, Report& reply, const char* what)
{
	reply = report(ReportSize, {ReportId});
	return this->command({command}, what) && getFeature(reply, ReportSize, what);
}

bool UsbRgbGigabyteFusion2::sendLedCounts(const Report& codes)
{
	return command({SetLedCounts, codes.at(0), codes.at(1), codes.at(2)}, "the RGB Fusion LED counts");
}

bool UsbRgbGigabyteFusion2::readInfo()
{
	Report info;
	if (!readReport(ReadInfo, info, "the RGB Fusion information"))
	{
		return false;
	}
	_supportFlags = info.at(SupportFlagsOffset);
	_ledCountCodes = info.mid(LedCountsOffset, LedCountsSize);
	const QString product = text(info, ProductOffset, ProductSize);
	setBoard(product.isEmpty() ? QStringLiteral("RGB Fusion 2") : product);

	// One calibration value per header: the IT5711 has two more in a second report.
	QVector<uint32_t> calibrations{readUint32(info, Calibration0Offset), readUint32(info, Calibration0Offset + 4)};
	if (_productId == ProductIdIT5711)
	{
		Report calibration;
		if (!readReport(ReadCalibration, calibration, "the RGB Fusion calibration"))
		{
			return false;
		}
		calibrations << readUint32(calibration, Calibration2Offset) << readUint32(calibration, Calibration2Offset + 4);
	}

	_channelOrders.clear();
	for (int i = 0; i < calibrations.size(); ++i)
	{
		// The color order of the strip: the byte positions of blue, green and red, from low to high.
		const uint32_t value = calibrations.at(i);
		const ChannelOrder order{static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
		const bool isValid = (value >> 24) == 0 && order.red < 3 && order.green < 3 && order.blue < 3 &&
			order.red != order.green && order.red != order.blue && order.green != order.blue;
		_channelOrders.append(isValid ? order : Grb);
		addHeader(i + 1, QLatin1String(Headers[i].name), MaxLeds);
	}
	return true;
}

bool UsbRgbGigabyteFusion2::enterDirectMode()
{
	const int index = header().number - 1;
	// The LED count setting counts RGB LEDs: an RGBW strip needs 4 bytes for each of its LEDs.
	const int bytesPerLed = ledType() == LedType::Rgbw ? RgbwBytes : RgbBytes;
	const int controllerLeds = (ledCount() * bytesPerLed + RgbBytes - 1) / RgbBytes;
	Report codes = _ledCountCodes;
	const int shift = index % 2 == 0 ? 0 : 4;
	codes[index / 2] = static_cast<uint8_t>((codes[index / 2] & ~(0x0F << shift)) | ledCountCode(controllerLeds) << shift);

	// Windows' dynamic lighting would take the controller over again. Without a later restore, a
	// running effect of the header is ended too; with one it stays, as the controller cannot report it.
	if (((_supportFlags & LampArraySupported) != 0 && !command({EnableLampArray, 0}, "the RGB Fusion lamp array switch")) ||
		(!restoreLater() && !endHeaderEffect(index)) ||
		!sendLedCounts(codes) ||
		!command({DisableBuiltinEffects, Headers[index].effectBit}, "the RGB Fusion effect switch"))
	{
		return false;
	}
	delayNextReport(EffectSwitchTimeMs);
	return true;
}

bool UsbRgbGigabyteFusion2::endHeaderEffect(int index)
{
	// Static black, in the effect register of the LED: 0x20 + LED, from LED 8 on 0x90 + LED - 8.
	const int led = FirstHeaderEffectLed + index;
	const uint32_t zone = 1U << led;
	const auto effectRegister = static_cast<uint8_t>(led < 8 ? 0x20 + led : 0x90 + led - 8);
	return command({effectRegister, static_cast<uint8_t>(zone), static_cast<uint8_t>(zone >> 8), 0, 0, 0, 0, 0, 0, 0,
			StaticEffect, 0xFF}, "the RGB Fusion header effect") &&
		applyEffects();
}

bool UsbRgbGigabyteFusion2::applyEffects()
{
	return command({ApplyEffects, 0xFF, static_cast<uint8_t>(_productId == ProductIdIT5711 ? 0x07 : 0x00)}, "the RGB Fusion effect update");
}

bool UsbRgbGigabyteFusion2::sendColors(const QVector<ColorRgb>& colors)
{
	const int count = static_cast<int>(colors.size());
	Report bytes(count * RgbBytes, 0);
	putColors(bytes, 0, colors, 0, count, _channelOrders.at(header().number - 1));
	return sendBytes(bytes);
}

bool UsbRgbGigabyteFusion2::sendRgbwColors(const QVector<ColorRgbw>& colors)
{
	const int count = static_cast<int>(colors.size());
	Report bytes(count * RgbwBytes, 0);
	putColors(bytes, 0, colors, 0, count, _channelOrders.at(header().number - 1));
	return sendBytes(bytes);
}

bool UsbRgbGigabyteFusion2::sendBytes(Report bytes)
{
	bytes.resize((static_cast<int>(bytes.size()) + RgbBytes - 1) / RgbBytes * RgbBytes);
	const uint8_t colorReport = Headers[header().number - 1].colorReport;
	return forEachPacket(static_cast<int>(bytes.size()), LedsPerPacket * RgbBytes, [&](int first, int count, bool /*isLast*/) {
		Report packet = report(ReportSize, {ReportId, colorReport, static_cast<uint8_t>(first), static_cast<uint8_t>(first >> 8),
			static_cast<uint8_t>(count)});
		std::copy_n(bytes.constBegin() + first, count, packet.begin() + ColorOffset);
		return sendFeature(packet, "RGB Fusion colors");
	});
}

bool UsbRgbGigabyteFusion2::restore()
{
	if (!command({DisableBuiltinEffects, 0}, "the RGB Fusion effect switch"))
	{
		return false;
	}
	delayNextReport(EffectSwitchTimeMs);
	return sendLedCounts(_ledCountCodes) && applyEffects();
}
