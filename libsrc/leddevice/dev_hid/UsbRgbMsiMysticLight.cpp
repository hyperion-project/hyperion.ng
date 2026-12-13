#include "UsbRgbMsiMysticLight.h"

#include <cstdio>

namespace
{
constexpr uint16_t VendorId = 0x1462;
// Some boards share these IDs and carry their board ID in the serial number.
constexpr uint16_t CommonVendorId = 0x0DB0;
constexpr uint16_t CommonProductId = 0x0076;

// OpenRGB leaves the controller 13 ms between reports.
constexpr std::chrono::milliseconds ReportGap{13};

constexpr uint8_t SettingsReportId = 0x52;
constexpr size_t SettingsSize = 185;
constexpr uint8_t FrameReportId = 0x53;
constexpr size_t FrameHeaderSize = 5;
constexpr int MaxHeaderLeds[] = {200, 240};
constexpr const char* HeaderNames[] = {"JRAINBOW1 / JARGB_V2_1", "JRAINBOW2 / JARGB_V2_2"};
constexpr size_t ZoneOffsets[] = {31, 42};
constexpr size_t ZoneSize = 11;
constexpr size_t OnboardZoneMode = 74;
constexpr size_t OnboardZoneFlags = 82;

constexpr uint8_t DirectMode = 0x25;
constexpr uint8_t FullBrightness = 0x29;
constexpr uint8_t UseCustomColor = 0x80;
constexpr uint8_t SyncArgbHeaders = 0x0e; // JRAINBOW1, JRAINBOW2 and JCORSAIR follow the on-board zone.

enum Headers : uint8_t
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

const Board* findBoard(uint16_t id)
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

uint16_t boardIdOf(const UsbRgbController::DeviceId& id)
{
	return UsbRgbMsiMysticLight::boardId(id.vendorId, id.productId, id.serialNumber);
}
}

UsbRgbMsiMysticLight::UsbRgbMsiMysticLight(Hid& hid, const DeviceId& id)
	: UsbRgbController(hid, "MSI", ReportGap)
	, _boardId(boardIdOf(id))
{
}

bool UsbRgbMsiMysticLight::supports(const DeviceId& id)
{
	// The controller is a Generic Desktop collection. The Linux libusb backend reports no usage page.
	return (id.usagePage == 0 || id.usagePage == 0x0001) && findBoard(boardIdOf(id)) != nullptr;
}

uint16_t UsbRgbMsiMysticLight::boardId(uint16_t vendorId, uint16_t productId, std::wstring_view serialNumber)
{
	if (vendorId == VendorId)
	{
		return productId;
	}
	if (vendorId != CommonVendorId || productId != CommonProductId || serialNumber.size() < 4)
	{
		return 0;
	}

	// MS-7D90 reports 7D9022120204, for example.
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

bool UsbRgbMsiMysticLight::readInfo()
{
	const Board* const board = findBoard(_boardId);
	if (board == nullptr)
	{
		return fail("Not the Mystic Light controller of a supported board");
	}

	char name[8];
	std::snprintf(name, sizeof(name), "MS-%04X", static_cast<unsigned>(_boardId));
	setBoard(name);
	for (int header : {Header1, Header2})
	{
		if ((board->headers & header) != 0)
		{
			addHeader(header, HeaderNames[header - 1], MaxHeaderLeds[header - 1]);
		}
	}
	return true;
}

bool UsbRgbMsiMysticLight::enterDirectMode()
{
	// Windows may report one byte more than the report holds, as OpenRGB notes.
	Report settings(SettingsSize + 1);
	settings[0] = SettingsReportId;
	if (!getFeature(settings, SettingsSize, "the Mystic Light settings"))
	{
		return false;
	}
	settings.resize(SettingsSize);
	settings.back() = 0; // Keep transient updates, and the later restore, out of flash.
	_savedSettings = settings;

	const int index = header().number - 1;
	const size_t zone = ZoneOffsets[index];
	std::fill_n(settings.begin() + zone, ZoneSize, 0);
	settings[zone] = DirectMode;
	settings[zone + 4] = FullBrightness; // Brightness is scaled in software.
	settings[zone + 8] = UseCustomColor;
	settings[zone + 10] = static_cast<uint8_t>(MaxHeaderLeds[index]);
	// Per-LED output needs the on-board zone in direct mode, which is never fed. As in OpenRGB's
	// basic per-LED mode no ARGB header follows it, so the other header keeps its own effect.
	settings[OnboardZoneMode] = DirectMode;
	settings[OnboardZoneFlags] = static_cast<uint8_t>((settings[OnboardZoneFlags] | UseCustomColor) & ~SyncArgbHeaders);

	return sendFeature(settings, "the Mystic Light settings") && sendFeature(blackFrame(), "a Mystic Light frame");
}

UsbRgbController::Report UsbRgbMsiMysticLight::blackFrame() const
{
	Report frame(FrameHeaderSize + MaxHeaderLeds[1] * 3);
	frame[0] = FrameReportId;
	frame[1] = DirectMode;
	frame[2] = 0x04;
	frame[3] = static_cast<uint8_t>(header().number - 1);
	return frame;
}

bool UsbRgbMsiMysticLight::sendColors(const std::vector<ColorRgb>& colors)
{
	Report frame = blackFrame();
	putColors(frame.data() + FrameHeaderSize, colors.data(), colors.size(), Rgb);
	return sendFeature(frame, "a Mystic Light frame");
}

bool UsbRgbMsiMysticLight::restore()
{
	return sendFeature(blackFrame(), "a Mystic Light frame") && sendFeature(_savedSettings, "the Mystic Light settings");
}
