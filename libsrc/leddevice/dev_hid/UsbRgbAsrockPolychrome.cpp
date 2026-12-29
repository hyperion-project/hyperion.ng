#include "UsbRgbAsrockPolychrome.h"

#include <algorithm>

namespace
{
constexpr uint16_t VendorId = 0x26CE;
constexpr uint16_t MotherboardProductId = 0x01A2;
constexpr uint16_t DeskminiStripProductId = 0x01A6;

constexpr int RequestSize = 65;
constexpr int ReplySize = 64;
constexpr int ValueOffset = 4;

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
constexpr int ZoneCount = 8;
constexpr int ZoneStateSize = 7;

constexpr uint8_t DirectMode = 0x0F;
constexpr uint8_t DefaultSpeed = 0xE0;
constexpr uint8_t FullBrightness = 0xFF;

constexpr int MaxLeds = 100;

// Zones of the addressable headers, in the order of their numbers.
const QVector<uint8_t> AddressableZones{0x02, 0x03, 0x07};
constexpr const char* HeaderNames[] = {"Addressable header 1", "Addressable header 2", "Addressable header 3 / Audio"};
}

UsbRgbAsrockPolychrome::UsbRgbAsrockPolychrome(Hid& hid, const DeviceId& id)
	: UsbRgbController(hid, QStringLiteral("ASRock"))
	, _product(id.product)
{
}

bool UsbRgbAsrockPolychrome::supports(const DeviceId& id)
{
	return id.vendorId == VendorId && (id.productId == MotherboardProductId || id.productId == DeskminiStripProductId);
}

bool UsbRgbAsrockPolychrome::request(std::initializer_list<uint8_t> bytes, Report& reply, const char* what)
{
	Report packet = report(RequestSize, {0});
	std::copy(bytes.begin(), bytes.end(), packet.begin() + 1);
	reply.fill(0, ReplySize);
	return exchange(packet, reply, what);
}

bool UsbRgbAsrockPolychrome::writeConfig(uint8_t config, const Report& values, const char* what)
{
	Report packet = report(RequestSize, {0, WriteConfig, 0, config});
	std::copy(values.begin(), values.end(), packet.begin() + ValueOffset);
	Report reply(ReplySize, 0);
	return exchange(packet, reply, what);
}

bool UsbRgbAsrockPolychrome::readZone(Report& state)
{
	Report reply;
	if (!request({ReadZone, 0, zone()}, reply, "the Polychrome zone state request"))
	{
		return false;
	}
	// Modes from 0x0F on, such as the chunk commands, all mean direct mode, as in OpenRGB.
	state = reply.mid(ValueOffset, ZoneStateSize);
	state[0] = qMin(state.at(0), DirectMode);
	return true;
}

bool UsbRgbAsrockPolychrome::writeZone(const Report& state, const char* what)
{
	Report packet = report(RequestSize, {0, SetZone, 0, zone()});
	std::copy(state.begin(), state.end(), packet.begin() + ValueOffset);

	// A request that ends the synchronization of all zones does only that and has to be repeated.
	Report current;
	for (int attempt = 0; attempt < 2 && current != state; ++attempt)
	{
		Report reply(ReplySize, 0);
		if (!exchange(packet, reply, what) || !readZone(current))
		{
			return false;
		}
	}
	return true;
}

bool UsbRgbAsrockPolychrome::isPresent(int zone) const
{
	return _zoneSizes.at(zone) != ZoneUnavailable && (_presentZones >> zone & 1) != 0;
}

uint8_t UsbRgbAsrockPolychrome::zone() const
{
	return AddressableZones.at(header().number - 1);
}

bool UsbRgbAsrockPolychrome::readInfo()
{
	setBoard(_product.isEmpty() ? QStringLiteral("Polychrome USB") : _product);

	Report reply;
	if (!request({ReadConfig, 0, ZoneSizesConfig}, reply, "the Polychrome zone sizes request"))
	{
		return false;
	}
	_zoneSizes = reply.mid(ValueOffset, ZoneCount);
	if (!request({ReadConfig, 0, RgSwapConfig}, reply, "the Polychrome RGSWAP request"))
	{
		return false;
	}
	_rgSwap = reply.at(ValueOffset);
	if (!request({ReadConfig, 0, PresentZonesConfig}, reply, "the Polychrome zone request"))
	{
		return false;
	}
	_presentZones = reply.at(ValueOffset);

	for (int i = 0; i < AddressableZones.size(); ++i)
	{
		if (isPresent(AddressableZones.at(i)))
		{
			addHeader(i + 1, QLatin1String(HeaderNames[i]), MaxLeds);
		}
	}
	return true;
}

bool UsbRgbAsrockPolychrome::enterDirectMode()
{
	if (!readZone(_savedZone))
	{
		return false;
	}

	// A size of 30 reads back as an unavailable zone, so such a strip gets one dark LED more.
	Report sizes = _zoneSizes;
	sizes[zone()] = static_cast<uint8_t>(ledCount() == ZoneUnavailable ? ledCount() + 1 : ledCount());
	// OpenRGB notes that RGSWAP makes direct mode flicker. Without it, a header puts out the bytes as they come.
	const auto rgSwap = static_cast<uint8_t>(_rgSwap & ~(1 << zone()));
	return writeConfig(ZoneSizesConfig, sizes, "the Polychrome zone sizes") &&
		writeConfig(RgSwapConfig, {rgSwap}, "the Polychrome RGSWAP setting") &&
		writeZone({DirectMode, 0, 0, 0, DefaultSpeed, FullBrightness, 0}, "the Polychrome direct mode");
}

bool UsbRgbAsrockPolychrome::sendColors(const QVector<ColorRgb>& colors)
{
	// One stream carries the LEDs of all zones in zone order, each zone as large as its size
	// setting, padded to the largest possible frame plus 8 LEDs.
	const int count = static_cast<int>(colors.size());
	int offset = 0;
	int maxLeds = 8;
	for (int i = 0; i < ZoneCount; ++i)
	{
		if (isPresent(i))
		{
			offset += i < zone() ? _zoneSizes.at(i) : 0;
			maxLeds += AddressableZones.contains(static_cast<uint8_t>(i)) ? MaxLeds : _zoneSizes.at(i);
		}
	}
	Report stream(qMax(maxLeds, offset + count) * 3, 0);
	putColors(stream, offset * 3, colors, 0, count, Grb);

	// The first chunk holds 18 LEDs, the others 19. The controller acknowledges each.
	Report reply;
	for (int sent = 0; sent < stream.size();)
	{
		const bool isFirst = sent == 0;
		Report packet = isFirst ? report(RequestSize, {0, SetZone, 0, 0xFF, FirstColorChunk, 0, 0, 0xFF}) :
			report(RequestSize, {0, SetZone, 0, 0xFF, NextColorChunk});
		const int dataOffset = isFirst ? 9 : 5;
		const int chunkSize = qMin(isFirst ? 54 : 57, static_cast<int>(stream.size()) - sent);
		std::copy_n(stream.constBegin() + sent, chunkSize, packet.begin() + dataOffset);
		packet.last() = ChunkTrailer;
		reply.fill(0, ReplySize);
		if (!exchange(packet, reply, "Polychrome colors"))
		{
			return false;
		}
		sent += chunkSize;
	}
	return true;
}

bool UsbRgbAsrockPolychrome::restore()
{
	return writeConfig(ZoneSizesConfig, _zoneSizes, "the Polychrome zone sizes") &&
		writeConfig(RgSwapConfig, {_rgSwap}, "the Polychrome RGSWAP setting") &&
		writeZone(_savedZone, "the Polychrome zone state");
}
