#include "UsbRgbGigabyteFusion2.h"

#include <algorithm>

namespace
{
constexpr uint16_t VendorId = 0x048D;
constexpr uint16_t ProductIds[] = {0x8297, 0x5702, 0x8950, 0x5711};
constexpr uint16_t ProductIdIT5711 = 0x5711;
constexpr uint16_t UsagePage = 0xFF89;
constexpr uint16_t Usage = 0x00CC;

constexpr size_t ReportSize = 64;
constexpr uint8_t ReportId = 0xCC;

constexpr uint8_t ApplyEffects = 0x28;
constexpr uint8_t DisableBuiltinEffects = 0x32;
constexpr uint8_t SetLedCounts = 0x34;
constexpr uint8_t EnableLampArray = 0x48;
constexpr uint8_t ReadInfo = 0x60;
constexpr uint8_t ReadCalibration = 0x61;

constexpr uint8_t LampArraySupported = 0x02;
constexpr size_t LedsPerPacket = 19;
constexpr size_t ColorOffset = 5;
// The controller needs time to switch the built-in effects, as OpenRGB notes.
constexpr std::chrono::milliseconds EffectSwitchTime{50};

// Offsets in the information report.
constexpr size_t SupportFlagsOffset = 11;
constexpr size_t LedCountsOffset = 8;
constexpr size_t ProductOffset = 12;
constexpr size_t ProductSize = 28;
constexpr size_t Calibration0Offset = 44;
constexpr size_t Calibration2Offset = 4; // In the IT5711 calibration report.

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
	const auto limit = std::find_if(std::begin(Limits), std::end(Limits), [ledCount](int value) { return ledCount <= value; });
	return static_cast<uint8_t>(limit - std::begin(Limits));
}

uint32_t readUint32(const UsbRgbController::Report& report, size_t offset)
{
	return report[offset] | report[offset + 1] << 8 | report[offset + 2] << 16 | static_cast<uint32_t>(report[offset + 3]) << 24;
}
}

UsbRgbGigabyteFusion2::UsbRgbGigabyteFusion2(Hid& hid, const DeviceId& id)
	: UsbRgbController(hid, "Gigabyte")
	, _productId(id.productId)
{
}

bool UsbRgbGigabyteFusion2::supports(const DeviceId& id)
{
	return id.vendorId == VendorId &&
		std::find(std::begin(ProductIds), std::end(ProductIds), id.productId) != std::end(ProductIds) &&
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

bool UsbRgbGigabyteFusion2::sendLedCounts(const std::array<uint8_t, 3>& codes)
{
	return command({SetLedCounts, codes[0], codes[1], codes[2]}, "the RGB Fusion LED counts");
}

bool UsbRgbGigabyteFusion2::readInfo()
{
	Report info;
	if (!readReport(ReadInfo, info, "the RGB Fusion information"))
	{
		return false;
	}
	_supportFlags = info[SupportFlagsOffset];
	std::copy_n(info.begin() + LedCountsOffset, _ledCountCodes.size(), _ledCountCodes.begin());
	const auto productBegin = info.begin() + ProductOffset;
	const std::string product(productBegin, std::find(productBegin, productBegin + ProductSize, 0));
	setBoard(product.empty() ? std::string("RGB Fusion 2") : product);

	std::array<uint32_t, 4> calibrations{readUint32(info, Calibration0Offset), readUint32(info, Calibration0Offset + 4)};
	size_t headerCount = 2;
	if (_productId == ProductIdIT5711)
	{
		Report calibration;
		if (!readReport(ReadCalibration, calibration, "the RGB Fusion calibration"))
		{
			return false;
		}
		calibrations[2] = readUint32(calibration, Calibration2Offset);
		calibrations[3] = readUint32(calibration, Calibration2Offset + 4);
		headerCount = 4;
	}

	for (size_t i = 0; i < headerCount; ++i)
	{
		// The color order of the strip: the byte positions of blue, green and red, from low to high.
		const uint32_t value = calibrations[i];
		const ChannelOrder order{static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
		const bool isValid = (value >> 24) == 0 && order.red < 3 && order.green < 3 && order.blue < 3 &&
			order.red != order.green && order.red != order.blue && order.green != order.blue;
		_channelOrders[i] = isValid ? order : Grb;
		addHeader(static_cast<int>(i + 1), Headers[i].name, MaxLeds);
	}
	return true;
}

bool UsbRgbGigabyteFusion2::enterDirectMode()
{
	const auto index = static_cast<size_t>(header().number - 1);
	std::array<uint8_t, 3> codes = _ledCountCodes;
	const int shift = index % 2 == 0 ? 0 : 4;
	codes[index / 2] = static_cast<uint8_t>((codes[index / 2] & ~(0x0F << shift)) | ledCountCode(ledCount()) << shift);

	// Windows' dynamic lighting would take the controller over again.
	if (((_supportFlags & LampArraySupported) != 0 && !command({EnableLampArray, 0}, "the RGB Fusion lamp array switch")) ||
		!sendLedCounts(codes) ||
		!command({DisableBuiltinEffects, Headers[index].effectBit}, "the RGB Fusion effect switch"))
	{
		return false;
	}
	delayNextReport(EffectSwitchTime);
	return true;
}

bool UsbRgbGigabyteFusion2::sendColors(const std::vector<ColorRgb>& colors)
{
	const auto index = static_cast<size_t>(header().number - 1);
	return forEachPacket(colors.size(), LedsPerPacket, [&](size_t first, size_t count, bool /*isLast*/) {
		Report packet = report(ReportSize, {ReportId, Headers[index].colorReport, static_cast<uint8_t>(first * 3),
			static_cast<uint8_t>(first * 3 >> 8), static_cast<uint8_t>(count * 3)});
		putColors(packet.data() + ColorOffset, colors.data() + first, count, _channelOrders[index]);
		return sendFeature(packet, "RGB Fusion colors");
	});
}

bool UsbRgbGigabyteFusion2::restore()
{
	if (!command({DisableBuiltinEffects, 0}, "the RGB Fusion effect switch"))
	{
		return false;
	}
	delayNextReport(EffectSwitchTime);
	return sendLedCounts(_ledCountCodes) &&
		command({ApplyEffects, 0xFF, static_cast<uint8_t>(_productId == ProductIdIT5711 ? 0x07 : 0x00)}, "the RGB Fusion effect update");
}
