#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace msimysticlight
{
// Wire format of the 185-byte MSI Mystic Light motherboard controllers, as documented by
// OpenRGB's MSIMotherboard185Controller. Only the per-LED (direct) mode of the first two
// addressable headers (JRAINBOW1/2, called JARGB_V2_1/2 on newer boards) is used.
constexpr uint16_t VendorId = 0x1462;
// Some boards share these IDs and carry their board ID in the serial number.
constexpr uint16_t CommonVendorId = 0x0DB0;
constexpr uint16_t CommonProductId = 0x0076;

constexpr int DefaultCurrentLimitMa = 2500;
constexpr int DefaultBrightness = 80;
constexpr int IdleCurrentMaPerLed = 1;
constexpr int FullChannelCurrentMa = 20;
constexpr uint8_t MaxHeaderLeds[] = {200, 240};
constexpr std::chrono::milliseconds ReportGap{13};
constexpr uint8_t SettingsReportId = 0x52;
constexpr uint8_t DirectMode = 0x25;
constexpr uint8_t UseCustomColor = 0x80;
constexpr uint8_t SyncArgbHeaders = 0x0e; // JRAINBOW1, JRAINBOW2 and JCORSAIR follow the on-board zone.
constexpr size_t FrameHeaderSize = 5;

using Settings = std::array<uint8_t, 185>;
using Frame = std::array<uint8_t, FrameHeaderSize + 240 * 3>;

enum Header : uint8_t
{
	Header1 = 1,
	Header2 = 2
};

struct Board
{
	uint16_t id;
	uint8_t headers;
};

// Boards for which OpenRGB (7c0a47cd) enables per-LED mode on JRAINBOW1 or JRAINBOW2 without
// a minimum firmware version. Zone-based boards are left out: they have no per-LED mode.
constexpr Board Boards[] = {
	{0x7C02, Header1 | Header2},  // MAG B450 TOMAHAWK MAX
	{0x7C60, Header1 | Header2},  // TRX40-A PRO
	{0x7C67, Header1},            // MAG B365M MORTAR
	{0x7C71, Header1 | Header2},  // MEG Z490 ACE
	{0x7C73, Header1 | Header2},  // MPG Z490 GAMING CARBON WIFI
	{0x7C75, Header1 | Header2},  // MPG Z490 GAMING PLUS
	{0x7C77, Header1 | Header2},  // MEG Z490I UNIFY
	{0x7C79, Header1 | Header2},  // MPG Z490 GAMING EDGE WIFI
	{0x7C80, Header1 | Header2},  // MAG Z490 TOMAHAWK
	{0x7C81, Header1 | Header2},  // MAG B460 TOMAHAWK
	{0x7C82, Header1},            // MAG B460M MORTAR WIFI
	{0x7C87, Header1 | Header2},  // B450M BAZOOKA MAX WIFI
	{0x7C90, Header1 | Header2},  // MPG B550 GAMING CARBON WIFI
	{0x7C91, Header1 | Header2},  // MAG B550 TOMAHAWK
	{0x7C92, Header1},            // MPG B550I GAMING EDGE WIFI
	{0x7C94, Header1 | Header2},  // MAG B550M MORTAR
	{0x7C95, Header1 | Header2},  // B550M PRO-VDH WIFI
	{0x7C98, Header1},            // Z490 PLUS
	{0x7D03, Header1 | Header2},  // MPG Z590 GODLIKE
	{0x7D06, Header1 | Header2},  // MPG Z590 GAMING FORCE
	{0x7D07, Header1 | Header2},  // MPG Z590 GAMING EDGE WIFI
	{0x7D08, Header1 | Header2},  // MAG Z590 TOMAHAWK
	{0x7D09, Header1 | Header2},  // Z590-A PRO WIFI
	{0x7D13, Header1 | Header2},  // MEG B550 UNIFY
	{0x7D14, Header1},            // A520M PRO
	{0x7D15, Header1 | Header2},  // MAG B560 TOMAHAWK WIFI
	{0x7D17, Header1 | Header2},  // MAG B560M MORTAR
	{0x7D18, Header1},            // MAG B560M PRO-VDH
	{0x7D19, Header1},            // MPG B560I GAMIING EDGE WIFI
	{0x7D20, Header1},            // MAG B560M PRO
	{0x7D25, Header1 | Header2},  // PRO Z690-A WIFI DDR4
	{0x7D27, Header1 | Header2},  // MEG Z690 ACE
	{0x7D28, Header1 | Header2},  // MEG Z690 UNIFY-X
	{0x7D29, Header1},            // MEG Z690I UNIFY
	{0x7D30, Header1 | Header2},  // MPG Z690 CARBON WIFI
	{0x7D31, Header1 | Header2},  // MPG EDGE WIFI DDR4
	{0x7D32, Header1 | Header2},  // MAG Z690 TOMAHAWK WIFI DDR4
	{0x7D33, Header1},            // PRO Z790-VC WIFI
	{0x7D36, Header1},            // PRO Z690-P DDR4
	{0x7D37, Header1 | Header2},  // PRO B760M-VC WIFI (MS-7D37) - fans on JRAINBOW2
	{0x7D38, Header1 | Header2},  // MEG Z590 UNIFY-X
	{0x7D40, Header1},            // MPG B760i EDGE WIFI DDR4
	{0x7D41, Header1 | Header2},  // MAG B660M TOMAHAWK WIFI DDR4
	{0x7D42, Header1 | Header2},  // MAG B660 MORTAR WIFI DDR4
	{0x7D43, Header1 | Header2},  // PRO B660M-A WIFI DDR4
	{0x7D46, Header1 | Header2},  // PRO H610M-G DDR4
	{0x7D50, Header1 | Header2},  // MEG X570S ACE MAX
	{0x7D51, Header1 | Header2},  // MEG X570S UNIFY-X MAX
	{0x7D52, Header1 | Header2},  // MPG X570S CARBON EK X
	{0x7D53, Header1 | Header2},  // MPG X570S EDGE MAX WIFI
	{0x7D54, Header1 | Header2},  // MAG X570S TOMAHAWK MAX WIFI
	{0x7D59, Header1 | Header2},  // PRO B660-A DDR4
	{0x7D67, Header1 | Header2},  // PRO X670-P WIFI
	{0x7D69, Header1 | Header2},  // MEG X670E ACE
	{0x7D70, Header1 | Header2},  // MPG X670E Carbon WIFI
	{0x7D73, Header1},            // MPG B650I EDGE WIFI
	{0x7D74, Header1 | Header2},  // MPG B650 CARBON WIFI
	{0x7D75, Header1 | Header2},  // MAG B650 TOMAHAWK WIFI
	{0x7D76, Header1 | Header2},  // MAG B650M MORTAR WIFI
	{0x7D77, Header1 | Header2},  // PRO B650M-A WIFI
	{0x7D78, Header1 | Header2},  // PRO B650-P WIFI
	{0x7D86, Header1 | Header2},  // MEG Z790 ACE
	{0x7D89, Header1 | Header2},  // MPG Z790 CARBON WIFI
	{0x7D90, Header1 | Header2},  // B760M BOMBER DDR4, PRO B760M-G DDR4 (tested)
	{0x7D91, Header1 | Header2},  // MAG Z790 TOMAHAWK WIFI
	{0x7D93, Header1 | Header2},  // Z790 GAMING PRO WIFI
	{0x7D96, Header1 | Header2},  // MAG B760 TOMAHAWK WIFI DDR5
	{0x7D97, Header1 | Header2},  // MAG B660 MORTAR MAX WIFI DDR4
	{0x7D98, Header1 | Header2},  // PRO B760-P WIFI DDR4
	{0x7D99, Header1 | Header2},  // PRO B760M-A WIFI DDR4
	{0x7E01, Header1 | Header2},  // MAG B760M MORTAR MAX
	{0x7E03, Header1},            // MPG Z790I EDGE WIFI
	{0x7E06, Header1 | Header2},  // PRO Z790-P WIFI DDR4
	{0x7E07, Header1 | Header2},  // PRO Z790-A WIFI DDR4
	{0x7E09, Header1 | Header2},  // B650M PROJECT ZERO
	{0x7E10, Header1 | Header2},  // MPG B650 EDGE WIFI
	{0x7E12, Header1 | Header2},  // MAG X670E TOMAHAWK WIFI
	{0x7E16, Header1 | Header2},  // X670E GAMING PLUS WIFI
	{0x7E24, Header1 | Header2},  // B650M GAMING PLUS WIFI
	{0x7E25, Header1 | Header2},  // MAG Z790 TOMAHAWK MAX WIFI
	{0x7E26, Header1 | Header2},  // B650 GAMING PLUS WIFI
	{0x7E27, Header1 | Header2},  // PRO B650M-P
	{0x7E30, Header1 | Header2},  // B650M GAMING WIFI (MS-7E30)
};

constexpr const Board* findBoard(uint16_t id)
{
	for (const Board& board : Boards)
	{
		if (board.id == id)
		{
			return &board;
		}
	}
	return nullptr;
}

constexpr bool hasHeader(const Board& board, int header)
{
	return header >= 1 && header <= 2 && (board.headers & (1 << (header - 1))) != 0;
}

// The board ID is the product ID, or for common IDs the first four hex digits of the serial
// number, which MS-7D90 also reports as 7D9022120204. Returns 0 for any other device.
constexpr uint16_t boardId(uint16_t vendorId, uint16_t productId, std::wstring_view serialNumber)
{
	if (vendorId == VendorId)
	{
		return productId;
	}
	if (vendorId != CommonVendorId || productId != CommonProductId || serialNumber.size() < 4)
	{
		return 0;
	}

	uint16_t id = 0;
	for (const wchar_t digit : serialNumber.substr(0, 4))
	{
		int value = -1;
		if (digit >= L'0' && digit <= L'9')
		{
			value = digit - L'0';
		}
		else if (digit >= L'A' && digit <= L'F')
		{
			value = digit - L'A' + 10;
		}
		else if (digit >= L'a' && digit <= L'f')
		{
			value = digit - L'a' + 10;
		}
		if (value < 0)
		{
			return 0;
		}
		id = static_cast<uint16_t>(id << 4 | value);
	}
	return id;
}

struct Config
{
	int ledCount;
	int header;
	int brightness;
	int currentLimitMa;

	constexpr bool isValid() const
	{
		return header >= 1 && header <= 2 &&
			ledCount > 0 && ledCount <= MaxHeaderLeds[header - 1] &&
			brightness >= 0 && brightness <= 100 &&
			(currentLimitMa == 0 || currentLimitMa >= ledCount * IdleCurrentMaPerLed);
	}
};

inline void selectDirectMode(Settings& settings, const Config& config)
{
	const size_t zone = config.header == 1 ? 31 : 42;
	std::fill_n(settings.begin() + zone, 11, 0);
	settings[zone] = DirectMode;
	settings[zone + 4] = 0x29; // Full controller brightness, with scaling done in software.
	settings[zone + 8] = UseCustomColor;
	settings[zone + 10] = MaxHeaderLeds[config.header - 1];
	// Per-LED output needs the on-board zone in direct mode, which Hyperion never feeds.
	// As in OpenRGB's basic per-LED mode no ARGB header follows it, so the other one keeps its own effect.
	settings[74] = DirectMode;
	settings[82] = static_cast<uint8_t>((settings[82] | UseCustomColor) & ~SyncArgbHeaders);
	settings.back() = 0; // Keep transient updates out of flash.
}

inline Frame blackFrame(int header)
{
	return {0x53, DirectMode, 0x04, static_cast<uint8_t>(header - 1), 0};
}

template<typename Colors>
Frame encodeFrame(const Config& config, const Colors& colors)
{
	Frame frame = blackFrame(config.header);
	// Parenthesized so that the min macro of windows.h does not apply.
	const size_t count = (std::min)(static_cast<size_t>(config.ledCount), static_cast<size_t>(colors.size()));
	int numerator = config.brightness;
	int denominator = 100;
	if (config.currentLimitMa > 0)
	{
		int channelSum = 0;
		for (size_t i = 0; i < count; ++i)
		{
			const auto& color = colors[i];
			channelSum += color.red + color.green + color.blue;
		}

		// Black pixels still draw standby current. A wide budget also handles large external supplies.
		const int64_t channelBudget = (int64_t{config.currentLimitMa} - int64_t{config.ledCount} * IdleCurrentMaPerLed)
			* 255 / FullChannelCurrentMa;
		if (int64_t{config.brightness} * channelSum > 100 * channelBudget)
		{
			numerator = static_cast<int>(channelBudget);
			denominator = channelSum;
		}
	}
	const auto scale = [numerator, denominator](uint8_t channel) {
		return static_cast<uint8_t>(channel * numerator / denominator);
	};

	for (size_t i = 0; i < count; ++i)
	{
		const auto& color = colors[i];
		const size_t offset = FrameHeaderSize + i * 3;
		frame[offset] = scale(color.red);
		frame[offset + 1] = scale(color.green);
		frame[offset + 2] = scale(color.blue);
	}
	return frame;
}

// Identification pattern: every position of a header lit, so the end of the strip shows its
// LED count. Every 10th LED is red and every 50th blue, the others are dim white.
template<typename Color>
std::array<Color, 240> rulerColors()
{
	std::array<Color, 240> colors{};
	for (size_t i = 0; i < colors.size(); ++i)
	{
		const size_t position = i + 1;
		if (position % 50 == 0)
		{
			colors[i] = Color{0, 0, 255};
		}
		else if (position % 10 == 0)
		{
			colors[i] = Color{255, 0, 0};
		}
		else
		{
			colors[i] = Color{24, 24, 24};
		}
	}
	return colors;
}
}
