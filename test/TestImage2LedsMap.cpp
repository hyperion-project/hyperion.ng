
// Utils includes
#include <cstdlib>
#include <QCoreApplication>
#include <QResource>
#include <utils/Image.h>
#include <utils/jsonschema/QJsonFactory.h>
#include <utils/Logger.h>

// Hyperion includes
#include <hyperion/HyperionUtils.h>
#include <hyperion/ImageToLedsMap.h>

namespace {

bool expectColor(const char* name, const ColorRgb& color, int expectedRed, int expectedGreen)
{
	// red encodes the row, green the column of the test image; allow a deviation of 1 due to rounding
	const bool ok = std::abs(color.red - expectedRed) <= 1 && std::abs(color.green - expectedGreen) <= 1;
	if (!ok)
	{
		std::cerr << "FAILED " << name << ": expected row/column " << expectedRed << "/" << expectedGreen
				  << ", got " << int(color.red) << "/" << int(color.green) << '\n';
	}
	return ok;
}

bool testKeepAxisMapping(const QSharedPointer<Logger>& log)
{
	Image<ColorRgb> image(100, 100);
	for (int y = 0; y < 100; ++y)
	{
		for (int x = 0; x < 100; ++x)
		{
			image(x, y) = ColorRgb{uint8_t(y), uint8_t(x), 0};
		}
	}

	const QVector<Led> leds = {
		{0.1, 0.2, 0.0, 0.05, false, ColorOrder::ORDER_RGB},  // top edge
		{0.0, 0.05, 0.1, 0.2, false, ColorOrder::ORDER_RGB},  // left edge
		{0.0, 0.05, 0.0, 0.05, false, ColorOrder::ORDER_RGB}, // corner, not related to a single edge
		{0.0, 0.03, 0.0, 0.08, false, ColorOrder::ORDER_RGB}, // non-square corner area, taller than wide
		{0.0, 0.08, 0.0, 0.03, false, ColorOrder::ORDER_RGB}  // non-square corner area, wider than tall
	};

	const int horizontalBorder = 20;
	const int verticalBorder = 10;

	bool ok = true;

	const hyperion::ImageToLedsMap defaultMap(log, 100, 100, horizontalBorder, verticalBorder, leds);
	QVector<ColorRgb> colors = defaultMap.getMeanLedColor(image);
	ok &= expectColor("default: top LED", colors[0], 21, 21);
	ok &= expectColor("default: left LED", colors[1], 28, 11);
	ok &= expectColor("default: corner LED", colors[2], 21, 11);

	const hyperion::ImageToLedsMap keepMap(log, 100, 100, horizontalBorder, verticalBorder, leds, 0, 0, true);
	colors = keepMap.getMeanLedColor(image);
	// top/bottom LEDs keep their horizontal position, left/right LEDs keep their vertical position
	ok &= expectColor("keep axis: top LED", colors[0], 21, 14);
	ok &= expectColor("keep axis: left LED", colors[1], 14, 11);
	ok &= expectColor("keep axis: corner LED", colors[2], 21, 11);
	// the shape of corner areas must not influence the mapping; they are remapped on both axes
	const QVector<ColorRgb> defaultColors = defaultMap.getMeanLedColor(image);
	ok &= colors[3] == defaultColors[3];
	ok &= colors[4] == defaultColors[4];

	// Without borders, both modes are identical
	const hyperion::ImageToLedsMap noBorderMap(log, 100, 100, 0, 0, leds);
	const hyperion::ImageToLedsMap noBorderKeepMap(log, 100, 100, 0, 0, leds, 0, 0, true);
	ok &= noBorderMap.getMeanLedColor(image) == noBorderKeepMap.getMeanLedColor(image);

	return ok;
}

} // namespace

int main(int argc, char** argv)
{
	//Initialize tracing pattern for QT logging
	setTracingLogPattern();

	QSharedPointer<Logger> log = Logger::getInstance("TestImageLedsMap");
	Logger::setLogLevel(Logger::LogLevel::Info);

	QCoreApplication const app(argc, argv);
	Q_INIT_RESOURCE(resource);

	if (!testKeepAxisMapping(log))
	{
		return 1;
	}

	const QString schemaFile = ":/schema-settings-default.json";
	const QString configFile = ":/hyperion_default.settings";

	QJsonObject config;
	if (QJsonFactory::load(schemaFile, configFile, config) < 0)
	{
		std::cerr << "UNABLE TO LOAD CONFIGURATION" << '\n';
		return -1;
	}

	QJsonObject const instanceSettings = config["instance"].toObject();
	QJsonArray const ledLayout = instanceSettings["leds"].toArray();
	ColorOrder const colorOrder = hyperion::createColorOrder(instanceSettings["device"].toObject()["colorOrder"].toString("rgb"));
	const LedString ledString = LedString::createLedString(ledLayout, colorOrder, static_cast<int>(ledLayout.size()) );

	const ColorRgb testColor = {64, 123, 12};

	Image<ColorRgb> const image(64, 64, testColor);
	hyperion::ImageToLedsMap const map(log, 64, 64, 0, 0, ledString.leds());

	QVector<ColorRgb> ledColors(ledString.leds().size());
	map.getMeanLedColor(image, ledColors);

	std::cout << "[";
	for (const ColorRgb & color : ledColors)
	{
		std::cout << color;
	}
	std::cout << "]" << '\n';

	return 0;
}
