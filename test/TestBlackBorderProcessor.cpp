
// STL includes
#include <iostream>

#include <QCoreApplication>

// Utils includes
#include <utils/Image.h>
#include <utils/ColorRgb.h>

// Blackborder includes
#include "blackborder/BlackBorderProcessor.h"

using namespace hyperion;

Image<ColorRgb> createImage(unsigned width, unsigned height, unsigned topBorder, unsigned leftBorder)
{
	Image<ColorRgb> image(width, height);
	for (unsigned x=0; x<image.width(); ++x)
	{
		for (unsigned y=0; y<image.height(); ++y)
		{
			if (y < topBorder || y > ( height - topBorder ) || x < leftBorder || x > (width - leftBorder) )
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

int main(int argc, char** argv)
{
	//Initialize tracing pattern for QT logging
	setTracingLogPattern();

	QSharedPointer<Logger> log = Logger::getInstance("TestBlackBorderProcessor");
	Logger::setLogLevel(Logger::LogLevel::Debug);

	QCoreApplication const app(argc, argv);

	unsigned borderCnt  = 50;

	QJsonObject config;

	BlackBorderProcessor processor(config);

	// Start with 'no border' detection
	Image<ColorRgb> noBorderImage = createImage(64, 64, 0, 0);
	for (unsigned i=0; i<10; ++i)
	{
		bool newBorder = processor.process(noBorderImage);
		if (i == 0)
		{
			// Switch to 'no border' should immediate
			if (!newBorder)
			{
				std::cerr << "Failed to detect 'no border' when required" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
		else
		{
			if (newBorder)
			{
				std::cerr << "Incorrectly detected new border, when there in none" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
	}

	// Verify that the border is indeed
	if (processor.getCurrentBorder().unknown != false || processor.getCurrentBorder().horizontalSize != 0 || processor.getCurrentBorder().verticalSize != 0)
	{
		std::cerr << "Incorrectlty identified 'no border'" << std::endl;
		exit(EXIT_FAILURE);
	}

	int borderSize = 12;
	Image<ColorRgb> horzImage = createImage(64, 64, borderSize, 0);
	for (unsigned i=0; i<borderCnt*2; ++i)
	{
		bool newBorder = processor.process(horzImage);
		if (i == borderCnt+10)// 10 frames till new border gets a chance to proof consistency
		{
			if (!newBorder)
			{
				std::cerr << "Failed to detect 'horizontal border' when required after " << borderCnt << " images" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
		else
		{
			if (newBorder)
			{
				std::cerr << "Incorrectly detected new border, when there in none" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
	}

	if (processor.getCurrentBorder().unknown != false || processor.getCurrentBorder().horizontalSize != borderSize || processor.getCurrentBorder().verticalSize != 0)
	{

		std::cerr << "Incorrectlty found 'horizontal border' (" << processor.getCurrentBorder().unknown << "," << processor.getCurrentBorder().horizontalSize << "," << processor.getCurrentBorder().verticalSize << ")" << std::endl;
		exit(EXIT_FAILURE);
	}

	for (unsigned i=0; i<borderCnt*2; ++i)
	{

		bool newBorder = processor.process(noBorderImage);
		if (i == borderCnt+10)// 10 frames till new border gets a chance to proof consistency
		{
			if (!newBorder)
			{
				std::cerr << "Failed to detect 'no border' when required after " << borderCnt << " images" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
		else
		{
			if (newBorder)
			{
				std::cerr << "Incorrectly detected no border, when there in none" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
	}

		// Check switch back to no border
		if ( (processor.getCurrentBorder().unknown != false || processor.getCurrentBorder().horizontalSize != 0 || processor.getCurrentBorder().verticalSize != 0))
		{
			std::cerr << "Failed to switch back to 'no border'" << std::endl;
			exit(EXIT_FAILURE);
		}



	Image<ColorRgb> vertImage = createImage(64, 64, 0, borderSize);
	for (unsigned i=0; i<borderCnt*2; ++i)
	{
		bool newBorder = processor.process(vertImage);
		if (i == borderCnt+10)// 10 frames till new border gets a chance to proof consistency
		{
			if (!newBorder)
			{
				std::cerr << "Failed to detect 'vertical border' when required after " << borderCnt << " images" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
		else
		{
			if (newBorder)
			{
				std::cerr << "Incorrectly detected new border, when there in none" << std::endl;
				exit(EXIT_FAILURE);
			}
		}
	}

	if (processor.getCurrentBorder().unknown != false || processor.getCurrentBorder().horizontalSize != 0 || processor.getCurrentBorder().verticalSize != borderSize)
	{
		std::cerr << "Incorrectlty found 'vertical border'" << std::endl;
		exit(EXIT_FAILURE);
	}

	// Switching back also requires a consistent sequence of frames.
	for (unsigned i = 0; i <= borderCnt + 10; ++i)
	{
		const bool changed = processor.process(noBorderImage);
		if (changed != (i == borderCnt + 10))
		{
			std::cerr << "Incorrect timing when switching back to no border" << std::endl;
			return EXIT_FAILURE;
		}
	}
	if (processor.getCurrentBorder().unknown || processor.getCurrentBorder().verticalSize != 0 || processor.getCurrentBorder().horizontalSize != 0)
	{
		std::cerr << "Failed to switch back to no border" << std::endl;
		return EXIT_FAILURE;
	}

	constexpr char customMode[] = "letterbox";
	constexpr double customThreshold = 20.0;
	constexpr int customBorderFrameCnt = 2;
	constexpr int customUnknownFrameCnt = 3;
	constexpr int customMaxInconsistentCnt = 1;
	constexpr int customBlurRemoveCnt = 2;
	constexpr int borderChangeFrame = customMaxInconsistentCnt + customBorderFrameCnt;
	constexpr int unknownChangeFrame = customMaxInconsistentCnt + customUnknownFrameCnt;

	QJsonObject customConfig;
	customConfig["enable"] = true;
	customConfig["mode"] = customMode;
	customConfig["threshold"] = customThreshold;
	customConfig["borderFrameCnt"] = customBorderFrameCnt;
	customConfig["unknownFrameCnt"] = customUnknownFrameCnt;
	customConfig["maxInconsistentCnt"] = customMaxInconsistentCnt;
	customConfig["blurRemoveCnt"] = customBlurRemoveCnt;
	BlackBorderProcessor customProcessor(customConfig);
	if (!customProcessor.enabled() || !customProcessor.process(noBorderImage))
	{
		std::cerr << "Failed to initialize standalone processor" << std::endl;
		return EXIT_FAILURE;
	}
	if (customProcessor.process(noBorderImage))
	{
		std::cerr << "Unexpected change while stabilizing the initial border" << std::endl;
		return EXIT_FAILURE;
	}
	customProcessor.setHardDisable(true);
	if (customProcessor.enabled())
	{
		std::cerr << "Failed to hard-disable standalone processor" << std::endl;
		return EXIT_FAILURE;
	}
	customProcessor.setHardDisable(false);
	if (!customProcessor.enabled())
	{
		std::cerr << "Failed to restore standalone processor after hard-disable" << std::endl;
		return EXIT_FAILURE;
	}
	for (int i = 0; i <= borderChangeFrame; ++i)
	{
		if (customProcessor.process(horzImage) != (i == borderChangeFrame))
		{
			std::cerr << "Incorrect custom border frame count" << std::endl;
			return EXIT_FAILURE;
		}
	}
	if (customProcessor.getCurrentBorder().horizontalSize != borderSize - 1 + customBlurRemoveCnt || customProcessor.getCurrentBorder().verticalSize != 0)
	{
		std::cerr << "Incorrect custom blur removal" << std::endl;
		return EXIT_FAILURE;
	}
	for (int i = 0; i <= borderChangeFrame; ++i)
	{
		if (customProcessor.process(vertImage) != (i == borderChangeFrame))
		{
			std::cerr << "Incorrect custom " << customConfig["mode"].toString().toStdString() << " mode" << std::endl;
			return EXIT_FAILURE;
		}
	}
	if (customProcessor.getCurrentBorder().unknown || customProcessor.getCurrentBorder().horizontalSize != 0 || customProcessor.getCurrentBorder().verticalSize != 0)
	{
		std::cerr << customConfig["mode"].toString().toStdString() << " mode detected a vertical border" << std::endl;
		return EXIT_FAILURE;
	}
	Image<ColorRgb> dimImage(64, 64);
	for (unsigned x = 0; x < dimImage.width(); ++x)
		for (unsigned y = 0; y < dimImage.height(); ++y)
			dimImage(x, y) = {40, 40, 40};
	for (int i = 0; i <= unknownChangeFrame; ++i)
	{
		if (customProcessor.process(dimImage) != (i == unknownChangeFrame))
		{
			std::cerr << "Incorrect custom threshold or unknown frame count" << std::endl;
			return EXIT_FAILURE;
		}
	}
	if (!customProcessor.getCurrentBorder().unknown)
	{
		std::cerr << "Custom threshold did not detect an unknown border" << std::endl;
		return EXIT_FAILURE;
	}

	customConfig["enable"] = false;
	BlackBorderProcessor disabledProcessor(customConfig);
	if (disabledProcessor.enabled())
	{
		std::cerr << "Standalone processor ignored disabled configuration" << std::endl;
		return EXIT_FAILURE;
	}
	if (!disabledProcessor.process(noBorderImage) || !disabledProcessor.getCurrentBorder().unknown)
	{
		std::cerr << "Disabled processor did not return an unknown border" << std::endl;
		return EXIT_FAILURE;
	}
	disabledProcessor.setHardDisable(true);
	disabledProcessor.setHardDisable(false);
	if (disabledProcessor.enabled())
	{
		std::cerr << "Hard disable restored a disabled processor" << std::endl;
		return EXIT_FAILURE;
	}

	return 0;
}
