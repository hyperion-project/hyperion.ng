#include <grabber/dda/VirtualDesktop.h>
#include <iostream>

static bool expect(const Image<ColorRgb>& image, int x, int y, const ColorRgb& expected)
{
	const ColorRgb& actual = image(x, y);
	if (actual.red == expected.red && actual.green == expected.green && actual.blue == expected.blue)
		return true;
	std::cerr << "Unexpected pixel at " << x << "," << y << std::endl;
	return false;
}

int main()
{
	Image<ColorRgb> left(2, 2, ColorRgb::RED);
	Image<ColorRgb> right(4, 2, ColorRgb::BLUE);
	std::vector<VirtualDesktopFrame> frames{
		{QRect(-4, -2, 4, 4), &left},
		{QRect(2, 0, 4, 2), &right}
	};

	Image<ColorRgb> desktop(10, 4, ColorRgb::WHITE);
	composeVirtualDesktop(desktop, QRect(-4, -2, 10, 4), frames);
	if (!expect(desktop, 0, 0, ColorRgb::RED) || !expect(desktop, 3, 3, ColorRgb::RED) ||
		!expect(desktop, 4, 0, ColorRgb::BLACK) || !expect(desktop, 6, 0, ColorRgb::BLACK) ||
		!expect(desktop, 6, 2, ColorRgb::BLUE) || !expect(desktop, 9, 3, ColorRgb::BLUE))
		return 1;

	Image<ColorRgb> cropped(4, 2, ColorRgb::WHITE);
	composeVirtualDesktop(cropped, QRect(-3, -1, 8, 3), frames);
	if (!expect(cropped, 0, 0, ColorRgb::RED) || !expect(cropped, 0, 1, ColorRgb::RED) ||
		!expect(cropped, 1, 1, ColorRgb::BLACK) || !expect(cropped, 3, 0, ColorRgb::BLACK) ||
		!expect(cropped, 2, 1, ColorRgb::BLUE) || !expect(cropped, 3, 1, ColorRgb::BLUE))
		return 1;

	left(0, 0) = ColorRgb::GREEN;
	left(1, 1) = ColorRgb::WHITE;
	composeVirtualDesktop(desktop, QRect(-4, -2, 10, 4), frames);
	if (!expect(desktop, 0, 0, ColorRgb::GREEN) || !expect(desktop, 3, 3, ColorRgb::WHITE) ||
		!expect(desktop, 3, 0, ColorRgb::RED) || !expect(desktop, 0, 3, ColorRgb::RED))
		return 1;

	return 0;
}
