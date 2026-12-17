#include "UsbRgbAsusAura.h"

namespace
{
constexpr uint16_t VendorId = 0x0B05;
const QVector<uint16_t> MotherboardProductIds{0x18F3, 0x1939, 0x19AF, 0x1AA6, 0x1BED};

constexpr int ReportSize = 65;
constexpr uint8_t ReportId = 0xEC;

constexpr uint8_t RequestFirmwareVersion = 0x82;
constexpr uint8_t FirmwareVersionReply = 0x02;
constexpr int FirmwareVersionOffset = 2;
constexpr int FirmwareVersionSize = 16;
constexpr uint8_t RequestConfigTable = 0xB0;
constexpr uint8_t ConfigTableReply = 0x30;
constexpr uint8_t SelectChannelInfo = 0x31;
constexpr uint8_t RequestChannelInfo = 0xB1;
constexpr int MaxEffectChannels = 16;
constexpr uint8_t ChannelTypeMask = 0xF0;
constexpr uint8_t ChannelIndexMask = 0x0F;
constexpr uint8_t AddressableChannelType = 0x20;
constexpr uint8_t SwitchOutput = 0x38;
constexpr int SwitchOutputRepeats = 5;
constexpr uint8_t SelectGen1 = 0x52;
constexpr uint8_t SetEffect = 0x35;
constexpr uint8_t SetDirectColors = 0x40;

constexpr uint8_t DirectEffect = 0xFF;
constexpr uint8_t ApplyFlag = 0x80;
constexpr uint8_t OffsetAbove255Flag = 0x10;
constexpr int LedsPerPacket = 20;
constexpr int ColorOffset = 5;

// Offsets in the configuration table, which starts at byte 4 of its reply.
constexpr int ConfigTableOffset = 4;
constexpr int AddressableHeaderCount = 0x02;
constexpr int MainboardLedCount = 0x1B;

// OpenRGB's limit. A packet offset above 255 is sent with a flag, which allows up to 511.
constexpr int MaxLeds = 500;
}

UsbRgbAsusAura::UsbRgbAsusAura(Hid& hid, const DeviceId& /*id*/)
	: UsbRgbController(hid, QStringLiteral("ASUS"))
{
}

bool UsbRgbAsusAura::supports(const DeviceId& id)
{
	if (id.vendorId != VendorId || !MotherboardProductIds.contains(id.productId))
	{
		return false;
	}
	// 0x19AF has a second interface, of which only the vendor collection is the lighting controller.
	return id.productId != 0x19AF || id.usagePage == 0 || (id.usagePage == 0xFF72 && id.usage == 0x00A1);
}

bool UsbRgbAsusAura::request(uint8_t command, uint8_t replyCode, Report& reply, const char* what)
{
	// On Windows every open handle gets the input reports, also the replies to Armoury Crate's requests.
	discardInput();
	reply.fill(0, ReportSize);
	if (!exchange(report(ReportSize, {ReportId, command}), reply, what))
	{
		return false;
	}
	if (reply[1] != replyCode)
	{
		return fail(QStringLiteral("Unexpected reply to %1").arg(QLatin1String(what)));
	}
	return true;
}

bool UsbRgbAsusAura::readInfo()
{
	Report reply;
	if (!request(RequestFirmwareVersion, FirmwareVersionReply, reply, "the Aura firmware version request"))
	{
		return false;
	}
	const QString version = text(reply, FirmwareVersionOffset, FirmwareVersionSize);
	setBoard(version.isEmpty() ? QStringLiteral("Aura USB") : version);

	if (!request(RequestConfigTable, ConfigTableReply, reply, "the Aura configuration request"))
	{
		return false;
	}
	const uint8_t headerCount = reply[ConfigTableOffset + AddressableHeaderCount];
	const uint8_t mainboardLeds = reply[ConfigTableOffset + MainboardLedCount];

	// Unless the controller tells, guess: effect channel 0 belongs to the on-board LEDs, if there
	// are any, and AULA3-AR32 counts the addressable headers first.
	const int firstEffectChannel = mainboardLeds > 0 && !version.startsWith(QLatin1String("AULA3-AR32")) ? 1 : 0;
	_effectChannels.clear();
	for (int header = 1; header <= headerCount; ++header)
	{
		_effectChannels.append(static_cast<uint8_t>(firstEffectChannel + header - 1));
		addHeader(header, QStringLiteral("Addressable header %1").arg(header), MaxLeds);
	}
	readEffectChannels();
	return true;
}

void UsbRgbAsusAura::readEffectChannels()
{
	// Armoury Crate asks for the description of each effect channel: byte 3 of the reply holds its
	// type, 0x2N for addressable header N + 1, 0x1N for the on-board LEDs and 12 V headers, 0 after
	// the last channel. AULA3-AR42-0222 for example has five on-board channels and its header on 5.
	// The guess stays unless the controller describes every header, older firmware may not answer.
	QVector<int> reported(_effectChannels.size(), -1);
	Report reply;
	for (int channel = 0; channel < MaxEffectChannels; ++channel)
	{
		if (!sendOutput(report(ReportSize, {ReportId, SelectChannelInfo, static_cast<uint8_t>(channel)}), "the Aura channel selection") ||
			!request(RequestChannelInfo, SelectChannelInfo, reply, "the Aura channel description") ||
			reply[2] != channel || reply[3] == 0)
		{
			break;
		}
		const int headerIndex = reply[3] & ChannelIndexMask;
		if ((reply[3] & ChannelTypeMask) == AddressableChannelType && headerIndex < reported.size())
		{
			reported[headerIndex] = channel;
		}
	}
	if (!reported.contains(-1))
	{
		for (int i = 0; i < reported.size(); ++i)
		{
			_effectChannels[i] = static_cast<uint8_t>(reported.at(i));
		}
	}
}

bool UsbRgbAsusAura::enterDirectMode()
{
	// Armoury Crate's "Off" switches the LED output off below every effect, and direct mode stays dark
	// then. liquidctl's reset sequence switches it on again; Armoury Crate sends it more often.
	for (int i = 0; i < SwitchOutputRepeats; ++i)
	{
		if (!sendOutput(report(ReportSize, {ReportId, SwitchOutput, 0x01, 0x01}), "the Aura output switch") ||
			!sendOutput(report(ReportSize, {ReportId, SwitchOutput, 0x00, 0x01}), "the Aura output switch"))
		{
			return false;
		}
	}

	const uint8_t effectChannel = _effectChannels.at(header().number - 1);
	return sendOutput(report(ReportSize, {ReportId, SelectGen1, 0x53, 0x00, 0x01}), "the Aura mode selection") &&
		sendOutput(report(ReportSize, {ReportId, SetEffect, effectChannel, 0x00, 0x00, DirectEffect}), "the Aura direct mode");
}

bool UsbRgbAsusAura::sendColors(const QVector<ColorRgb>& colors)
{
	const auto channel = static_cast<uint8_t>(header().number - 1);
	return forEachPacket(static_cast<int>(colors.size()), LedsPerPacket, [&](int first, int count, bool isLast) {
		Report packet = report(ReportSize, {ReportId, SetDirectColors,
			static_cast<uint8_t>(channel | (isLast ? ApplyFlag : 0) | (first > 255 ? OffsetAbove255Flag : 0)),
			static_cast<uint8_t>(first > 255 ? first - 256 : first), static_cast<uint8_t>(count)});
		putColors(packet, ColorOffset, colors, first, count, Rgb);
		return sendOutput(packet, "Aura colors");
	});
}

bool UsbRgbAsusAura::restore()
{
	return sendColors(QVector<ColorRgb>(ledCount(), ColorRgb{0, 0, 0}));
}
