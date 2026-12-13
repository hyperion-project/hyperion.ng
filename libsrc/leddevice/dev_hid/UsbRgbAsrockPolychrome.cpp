#include "UsbRgbAsrockPolychrome.h"

#include <iterator>

namespace
{
constexpr uint16_t VendorId = 0x26CE;
constexpr uint16_t MotherboardProductId = 0x01A2;
constexpr uint16_t DeskminiStripProductId = 0x01A6;

constexpr size_t RequestSize = 65;
constexpr size_t ReplySize = 64;

constexpr uint8_t SetZone = 0x10;
constexpr uint8_t ReadZone = 0x11;
constexpr uint8_t ReadConfig = 0x14;
constexpr uint8_t WriteConfig = 0x15;
constexpr uint8_t FirstColorChunk = 0xE3;
constexpr uint8_t NextColorChunk = 0xE4;
constexpr uint8_t ChunkTrailer = 0x65;

constexpr uint8_t PresentZonesConfig = 0x01;
constexpr uint8_t ZoneSizesConfig = 0x02;
constexpr uint8_t RgSwapConfig = 0x03;
constexpr uint8_t ZoneUnavailable = 0x1E;

constexpr uint8_t DirectMode = 0x0F;
constexpr uint8_t DefaultSpeed = 0xE0;

constexpr int MaxLeds = 100;

// Zones of the addressable headers, in the order of their numbers.
constexpr uint8_t AddressableZones[] = {0x02, 0x03, 0x07};
constexpr const char* HeaderNames[] = {"Addressable header 1", "Addressable header 2", "Addressable header 3 / Audio"};

bool isAddressable(size_t zone)
{
	return std::find(std::begin(AddressableZones), std::end(AddressableZones), zone) != std::end(AddressableZones);
}
}

UsbRgbAsrockPolychrome::UsbRgbAsrockPolychrome(Hid& hid, const DeviceId& id)
	: UsbRgbController(hid, "ASRock")
{
	for (const wchar_t character : id.product)
	{
		_product += character < 0x80 ? static_cast<char>(character) : '?';
	}
}

bool UsbRgbAsrockPolychrome::supports(const DeviceId& id)
{
	return id.vendorId == VendorId && (id.productId == MotherboardProductId || id.productId == DeskminiStripProductId);
}

bool UsbRgbAsrockPolychrome::request(std::initializer_list<uint8_t> bytes, Report& reply, const char* what)
{
	Report packet = report(RequestSize, {0});
	std::copy(bytes.begin(), bytes.end(), packet.begin() + 1);
	reply.assign(ReplySize, 0);
	return exchange(packet, reply, what);
}

bool UsbRgbAsrockPolychrome::writeConfig(uint8_t config, const uint8_t* values, size_t count, const char* what)
{
	Report packet = report(RequestSize, {0, WriteConfig, 0, config});
	std::copy_n(values, count, packet.begin() + 4);
	Report reply(ReplySize);
	return exchange(packet, reply, what);
}

bool UsbRgbAsrockPolychrome::isPresent(size_t zone) const
{
	return _zoneSizes[zone] != ZoneUnavailable && (_presentZones >> zone & 1) != 0;
}

uint8_t UsbRgbAsrockPolychrome::zone() const
{
	return AddressableZones[header().number - 1];
}

bool UsbRgbAsrockPolychrome::readInfo()
{
	setBoard(_product.empty() ? std::string("Polychrome USB") : _product);

	Report reply;
	if (!request({ReadConfig, 0, ZoneSizesConfig}, reply, "the Polychrome zone sizes request"))
	{
		return false;
	}
	std::copy_n(reply.begin() + 4, _zoneSizes.size(), _zoneSizes.begin());
	if (!request({ReadConfig, 0, RgSwapConfig}, reply, "the Polychrome RGSWAP request"))
	{
		return false;
	}
	_rgSwap = reply[4];
	if (!request({ReadConfig, 0, PresentZonesConfig}, reply, "the Polychrome zone request"))
	{
		return false;
	}
	_presentZones = reply[4];

	for (size_t i = 0; i < std::size(AddressableZones); ++i)
	{
		if (isPresent(AddressableZones[i]))
		{
			addHeader(static_cast<int>(i + 1), HeaderNames[i], MaxLeds);
		}
	}
	return true;
}

bool UsbRgbAsrockPolychrome::enterDirectMode()
{
	Report reply;
	if (!request({ReadZone, 0, zone()}, reply, "the Polychrome zone state request"))
	{
		return false;
	}
	// Mode, the three color bytes and the speed. Modes from 0x0F on, such as the chunk
	// commands, all mean direct mode, as in OpenRGB.
	std::copy_n(reply.begin() + 4, _savedZone.size(), _savedZone.begin());
	_savedZone[0] = (std::min)(_savedZone[0], DirectMode);

	// A size of 30 reads back as an unavailable zone, so such a strip gets one dark LED more.
	ZoneSizes sizes = _zoneSizes;
	sizes[zone()] = static_cast<uint8_t>(ledCount() == ZoneUnavailable ? ledCount() + 1 : ledCount());
	// OpenRGB notes that RGSWAP makes direct mode flicker. The color order takes its place.
	const auto rgSwap = static_cast<uint8_t>(_rgSwap & ~(1 << zone()));
	return writeConfig(ZoneSizesConfig, sizes.data(), sizes.size(), "the Polychrome zone sizes") &&
		writeConfig(RgSwapConfig, &rgSwap, 1, "the Polychrome RGSWAP setting") &&
		request({SetZone, 0, zone(), DirectMode, 0, 0, 0, DefaultSpeed, 0xFF}, reply, "the Polychrome direct mode");
}

bool UsbRgbAsrockPolychrome::sendColors(const std::vector<ColorRgb>& colors)
{
	// One stream carries the LEDs of all zones in zone order, each zone as large as its size
	// setting, padded to the largest possible frame plus 8 LEDs.
	size_t offset = 0;
	size_t maxLeds = 8;
	for (size_t i = 0; i < _zoneSizes.size(); ++i)
	{
		if (isPresent(i))
		{
			offset += i < zone() ? _zoneSizes[i] : 0;
			maxLeds += isAddressable(i) ? MaxLeds : _zoneSizes[i];
		}
	}
	std::vector<uint8_t> stream((std::max)(maxLeds, offset + colors.size()) * 3);
	putColors(stream.data() + offset * 3, colors.data(), colors.size(), (_rgSwap >> zone() & 1) != 0 ? Rgb : Grb);

	// The first chunk holds 18 LEDs, the others 19. The controller acknowledges each.
	Report reply;
	for (size_t sent = 0; sent < stream.size();)
	{
		const bool isFirst = sent == 0;
		Report packet = isFirst ? report(RequestSize, {0, SetZone, 0, 0xFF, FirstColorChunk, 0, 0, 0xFF}) :
			report(RequestSize, {0, SetZone, 0, 0xFF, NextColorChunk});
		const size_t dataOffset = isFirst ? 9 : 5;
		const size_t count = (std::min)(isFirst ? size_t{54} : size_t{57}, stream.size() - sent);
		std::copy_n(stream.begin() + static_cast<std::ptrdiff_t>(sent), count, packet.begin() + static_cast<std::ptrdiff_t>(dataOffset));
		packet.back() = ChunkTrailer;
		reply.assign(ReplySize, 0);
		if (!exchange(packet, reply, "Polychrome colors"))
		{
			return false;
		}
		sent += count;
	}
	return true;
}

bool UsbRgbAsrockPolychrome::restore()
{
	Report reply;
	return writeConfig(ZoneSizesConfig, _zoneSizes.data(), _zoneSizes.size(), "the Polychrome zone sizes") &&
		writeConfig(RgSwapConfig, &_rgSwap, 1, "the Polychrome RGSWAP setting") &&
		request({SetZone, 0, zone(), _savedZone[0], _savedZone[1], _savedZone[2], _savedZone[3], _savedZone[4], 0xFF},
			reply, "the Polychrome zone state");
}
