#include <utils/ColorRgb.h>
#include <utils/ColorRgbw.h>
#include <utils/RgbToRgbw.h>

#include <iostream>

int main()
{
	bool ok = true;
	auto check = [&ok](const char* name, RGBW::WhiteAlgorithm algorithm, const ColorRgb& input, const ColorRgbw& expected) {
		ColorRgbw output {0, 0, 0, 0};
		RGBW::Rgb_to_Rgbw(input, &output, algorithm);
		if (!(output == expected))
		{
			std::cerr << name << ": " << input << " gave " << output.toQString().toStdString() << ", expected " << expected.toQString().toStdString() << '\n';
			ok = false;
		}
	};

	for (const auto algorithm : {RGBW::WhiteAlgorithm::COLD_WHITE, RGBW::WhiteAlgorithm::NEUTRAL_WHITE})
	{
		// Colours without a white part must not be changed
		check("no white part", algorithm, {255, 0, 0}, {255, 0, 0, 0});
		check("no white part", algorithm, {0, 255, 0}, {0, 255, 0, 0});
		check("no white part", algorithm, {0, 0, 255}, {0, 0, 255, 0});
		check("no white part", algorithm, {255, 128, 0}, {255, 128, 0, 0});
		check("no white part", algorithm, {0, 0, 0}, {0, 0, 0, 0});
	}

	// Only the share of the white LED is taken out of the colours
	check("cold white", RGBW::WhiteAlgorithm::COLD_WHITE, {255, 255, 255}, {155, 155, 155, 160});
	check("cold white", RGBW::WhiteAlgorithm::COLD_WHITE, {255, 128, 64}, {230, 103, 39, 40});
	check("neutral white", RGBW::WhiteAlgorithm::NEUTRAL_WHITE, {255, 255, 255}, {178, 178, 206, 112});
	check("neutral white", RGBW::WhiteAlgorithm::NEUTRAL_WHITE, {255, 128, 64}, {236, 109, 52, 28});

	return ok ? 0 : 1;
}
