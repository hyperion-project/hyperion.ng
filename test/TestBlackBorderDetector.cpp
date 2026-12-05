
// STL includes
#include <cstdlib>
#include <iostream>

// Hyperion includes
#include <utils/ColorRgb.h>

// Blackborder includes
#include <blackborder/BlackBorderDetector.h>

using namespace hyperion;

constexpr double detectorThreshold = 0.03;

Image<ColorRgb> createImage(unsigned width, unsigned height, unsigned topBorder, unsigned leftBorder)
{
	Image<ColorRgb> image(width, height);
	for (unsigned x=0; x<image.width(); ++x)
	{
		for (unsigned y=0; y<image.height(); ++y)
		{
			if (y < topBorder || y >= height - topBorder || x < leftBorder || x >= width - leftBorder)
			{
				image(x,y) = ColorRgb::BLACK;
			}
			else
			{
				image(x,y) = {255, 255, 255};
			}
		}
	}
	return image;
}

int TC_NO_BORDER()
{
	int result = 0;

	BlackBorderDetector detector(detectorThreshold);

	{
		Image<ColorRgb> image = createImage(64, 64, 0, 0);
		BlackBorder border = detector.process(image);
		if (border.unknown || border.horizontalSize != 0 || border.verticalSize != 0)
		{
			std::cerr << "Failed to correctly detect no border" << std::endl;
			result = -1;
		}
		else std::cout << "Correctly detected no border" << std::endl;
	}

	return result;
}

int TC_TOP_BORDER()
{
	int result = 0;

	BlackBorderDetector detector(detectorThreshold);

	{
		Image<ColorRgb> image = createImage(64, 64, 12, 0);
		BlackBorder border = detector.process(image);
		if (border.unknown || border.horizontalSize != 12 || border.verticalSize != 0)
		{
			std::cerr << "Failed to correctly detect horizontal border with correct size" << std::endl;
			result = -1;
		}
		else std::cout << "Correctly detected horizontal border with correct size" << std::endl;
	}

	return result;
}

int TC_LEFT_BORDER()
{
	int result = 0;

	BlackBorderDetector detector(detectorThreshold);

	{
		Image<ColorRgb> image = createImage(64, 64, 0, 12);
		BlackBorder border = detector.process(image);
		if (border.unknown || border.horizontalSize != 0 || border.verticalSize != 12)
		{
			std::cerr << "Failed to correctly detect vertical border with correct size" << std::endl;
			result = -1;
		}
		else std::cout << "Correctly detected vertical border with correct size" << std::endl;
	}

	return result;
}

int TC_DUAL_BORDER()
{
	int result = 0;

	BlackBorderDetector detector(detectorThreshold);

	{
		Image<ColorRgb> image = createImage(64, 64, 12, 12);
		BlackBorder border = detector.process(image);
		if (border.unknown || border.horizontalSize != 12 || border.verticalSize != 12)
		{
			std::cerr << "Failed to correctly detect two-sided border" << std::endl;
			result = -1;
		}
		else std::cout << "Correctly detected two-sided border" << std::endl;
	}
	return result;
}

int TC_UNKNOWN_BORDER()
{
	int result = 0;

	BlackBorderDetector detector(detectorThreshold);

	{
		Image<ColorRgb> image = createImage(64, 64, 30, 30);
		BlackBorder border = detector.process(image);
		if (!border.unknown)
		{
			std::cerr << "Failed to correctly detect unknown border" << std::endl;
			result = -1;
		}
		else std::cout << "Correctly detected unknown border" << std::endl;
	}
	return result;
}

int main()
{
	//Initialize tracing pattern for QT logging
	setTracingLogPattern();

	int result = 0;
	result |= TC_NO_BORDER();
	result |= TC_TOP_BORDER();
	result |= TC_LEFT_BORDER();
	result |= TC_DUAL_BORDER();
	result |= TC_UNKNOWN_BORDER();

	return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
