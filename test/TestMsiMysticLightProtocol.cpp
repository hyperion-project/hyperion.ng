// The checks must also run in release builds.
#undef NDEBUG
#include <cassert>

#include "../libsrc/leddevice/dev_hid/MsiMysticLightProtocol.h"

#include <limits>
#include <numeric>

namespace
{
struct Rgb
{
	uint8_t red;
	uint8_t green;
	uint8_t blue;
};
}

int main()
{
	using namespace msimysticlight;
	static_assert(boardId(VendorId, 0x7D90, L"") == 0x7D90);
	static_assert(boardId(CommonVendorId, CommonProductId, L"7E12A1B2C3D4") == 0x7E12);
	static_assert(boardId(CommonVendorId, CommonProductId, L"7e1") == 0);
	static_assert(boardId(CommonVendorId, CommonProductId, L"7G12A1B2C3D4") == 0);
	static_assert(boardId(CommonVendorId, 0x0077, L"7E12A1B2C3D4") == 0);
	static_assert(boardId(0x046D, 0xC534, L"") == 0);
	// A missing board fails to compile: constant evaluation cannot dereference nullptr.
	static_assert(hasHeader(*findBoard(0x7D90), 1) && hasHeader(*findBoard(0x7D90), 2));
	static_assert(hasHeader(*findBoard(0x7C67), 1) && !hasHeader(*findBoard(0x7C67), 2));
	static_assert(!hasHeader(*findBoard(0x7D90), 0) && !hasHeader(*findBoard(0x7D90), 3));
	static_assert(findBoard(0x7B93) == nullptr); // Zone-based only.
	static_assert(findBoard(0) == nullptr);

	static_assert(Config{150, 1, 80, 2500}.isValid());
	static_assert(Config{240, 2, 100, 3000}.isValid());
	static_assert(!Config{201, 1, 80, 2500}.isValid());
	static_assert(!Config{150, 0, 80, 2500}.isValid());
	static_assert(!Config{150, 3, 80, 2500}.isValid());
	static_assert(!Config{150, 1, 101, 2500}.isValid());
	static_assert(!Config{150, 1, 80, 149}.isValid());
	static_assert(!Config{150, 1, 80, -1}.isValid());
	static_assert(Config{150, 1, 80, 6000}.isValid());
	static_assert(Config{150, 1, 80, 0}.isValid());

	Settings settings{};
	settings.fill(0xff);
	settings[0] = SettingsReportId;
	selectDirectMode(settings, {150, 1, 80, 2500});
	assert(settings[31] == DirectMode && settings[41] == 200);
	assert(settings[42] == 0xff && settings[74] == DirectMode && settings[82] == 0xf1);
	assert(settings.back() == 0);
	selectDirectMode(settings, {150, 2, 80, 2500});
	assert(settings[42] == DirectMode && settings[52] == 240 && settings[82] == 0xf1);
	settings[82] = 0x07; // On-board zone with both ARGB headers synchronized.
	selectDirectMode(settings, {150, 1, 80, 2500});
	assert(settings[82] == 0x81);

	std::array<Rgb, 150> white{};
	white.fill({255, 255, 255});
	const Config strip{150, 1, 80, 2500};
	const Frame limited = encodeFrame(strip, white);
	assert(limited[5] == 66 && limited[454] == 66 && limited[455] == 0);
	const auto energyUnits = std::accumulate(limited.begin() + FrameHeaderSize, limited.end(), 0);
	assert(energyUnits * FullChannelCurrentMa <= (strip.currentLimitMa - strip.ledCount * IdleCurrentMaPerLed) * 255);
	const Frame external = encodeFrame(Config{150, 1, 80, 6000}, white);
	assert(external[5] == 165 && external[454] == 165 && external[455] == 0);
	const Frame unlimited = encodeFrame(Config{150, 1, 80, 0}, white);
	assert(unlimited[5] == 204 && unlimited[454] == 204 && unlimited[455] == 0);
	assert(encodeFrame(Config{150, 1, 80, std::numeric_limits<int>::max()}, white) == unlimited);

	const std::array<Rgb, 2> colors{{{200, 150, 100}, {255, 255, 255}}};
	const Frame single = encodeFrame(Config{1, 2, 80, 2500}, colors);
	assert((single == Frame{0x53, 0x25, 4, 1, 0, 160, 120, 80}));
	assert(encodeFrame(Config{150, 1, 0, 2500}, white) == blackFrame(1));
	assert(encodeFrame(Config{150, 1, 80, 150}, white) == blackFrame(1));

	const auto ruler = rulerColors<Rgb>();
	assert(ruler[8].red == 24 && ruler[8].green == 24 && ruler[8].blue == 24);
	assert(ruler[9].red == 255 && ruler[9].green == 0 && ruler[9].blue == 0);
	assert(ruler[49].red == 0 && ruler[49].blue == 255 && ruler[199].blue == 255 && ruler[239].red == 255);
	// All 200 positions of header 1 stay below the default current limit.
	const Frame rulerFrame = encodeFrame(Config{200, 1, 80, 2500}, ruler);
	assert(rulerFrame[5] == 19 && rulerFrame[5 + 9 * 3] == 204 && rulerFrame[5 + 49 * 3 + 2] == 204);
	assert(rulerFrame[5 + 199 * 3 + 2] == 204 && rulerFrame[5 + 200 * 3] == 0);
}
