#include <utils/ImageResampler.h>

#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
	constexpr int width = 8;
	constexpr int height = 8;
	std::vector<uint8_t> pixels(width * height * 4);
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			const int offset = (y * width + x) * 4;
			pixels[offset] = 3;
			pixels[offset + 1] = static_cast<uint8_t>(y);
			pixels[offset + 2] = static_cast<uint8_t>(x);
		}
	}

	ImageResampler resampler;
	Image<ColorRgb> output(1, 1);
	bool ok = true;
	auto check = [&](int expectedWidth, int expectedHeight, int expectedX, int expectedY) {
		if (output.width() != expectedWidth || output.height() != expectedHeight ||
			output.isNull() || output(0, 0).red != expectedX || output(0, 0).green != expectedY ||
			output(0, 0).blue != 3)
		{
			std::cerr << "Unexpected resampler output, expected " << expectedWidth << "x" << expectedHeight
					  << " with first source pixel " << expectedX << "," << expectedY << '\n';
			ok = false;
		}
	};
	auto process = [&]() {
		output.resize(1, 1);
		resampler.processImage(pixels.data(), width, height, width * 4, PixelFormat::BGR32, output);
	};

	resampler.setPixelDecimation(2);
	process();
	check(4, 4, 1, 1);

	resampler.setCropping(2, 0, 2, 0);
	process();
	check(3, 3, 3, 3);

	resampler.setCropping(0, 0, 0, 0);
	resampler.setVideoMode(VideoMode::VIDEO_3DSBS);
	process();
	check(2, 4, 1, 1);

	resampler.setVideoMode(VideoMode::VIDEO_3DTAB);
	process();
	check(4, 2, 1, 1);

	resampler.setVideoMode(VideoMode::VIDEO_2D);
	resampler.setPixelDecimation(1);
	process();
	check(8, 8, 0, 0);

	resampler.setCropping(7, 0, 0, 0);
	resampler.setPixelDecimation(8);
	process();
	if (!output.isNull())
	{
		std::cerr << "A cropped region too small to sample must produce an empty image\n";
		ok = false;
	}

	return ok ? 0 : 1;
}
