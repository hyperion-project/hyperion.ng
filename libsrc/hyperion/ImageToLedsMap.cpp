#include <hyperion/ImageToLedsMap.h>

Q_LOGGING_CATEGORY(imageToLedsMap_track, "hyperion.imageToLedsMap.track");
Q_LOGGING_CATEGORY(imageToLedsMap_calc, "hyperion.imageToLedsMap.calc");

using namespace hyperion;

namespace {

/// The frame edge a LED is located at
enum class LedEdge
{
	Horizontal,   // top or bottom edge
	Vertical,     // left or right edge
	Undetermined  // e.g. corners or areas not related to a single edge
};

///
/// Derives the edge of a LED from the position of its area.
/// The edge with the smaller distance to the area determines the result. If both distances are equal
/// (e.g. corner LEDs), the longer side of the area (in pixels) is used. If that is not decisive either,
/// the LED is treated as undetermined.
///
LedEdge classifyLedEdge(const Led& led, int width, int height)
{
	constexpr double epsilon = 1e-6;

	const double distanceX = qMin(led.minX_frac, 1.0 - led.maxX_frac);
	const double distanceY = qMin(led.minY_frac, 1.0 - led.maxY_frac);

	if (distanceY + epsilon < distanceX)
	{
		return LedEdge::Horizontal;
	}
	if (distanceX + epsilon < distanceY)
	{
		return LedEdge::Vertical;
	}

	const double areaWidth  = (led.maxX_frac - led.minX_frac) * width;
	const double areaHeight = (led.maxY_frac - led.minY_frac) * height;

	if (areaWidth > areaHeight + epsilon)
	{
		return LedEdge::Horizontal;
	}
	if (areaHeight > areaWidth + epsilon)
	{
		return LedEdge::Vertical;
	}
	return LedEdge::Undetermined;
}

} // namespace

ImageToLedsMap::ImageToLedsMap(
		QSharedPointer<Logger> log,
		int width,
		int height,
		int horizontalBorder,
		int verticalBorder,
		const QVector<Led>& leds,
		int reducedPixelSetFactor,
		int accuracyLevel,
		bool keepAxisMapping)
	: _log(log)
	, _width(width)
	, _height(height)
	, _horizontalBorder(horizontalBorder)
	, _verticalBorder(verticalBorder)
	, _keepAxisMapping(keepAxisMapping)
	, _nextPixelCount(reducedPixelSetFactor)
	, _clusterCount()
	, _colorsMap()
{
	TRACK_SCOPE();

	setAccuracyLevel(accuracyLevel);

	// Sanity check of the size of the borders (and width and height)
	Q_ASSERT(_width  > 2*_verticalBorder);
	Q_ASSERT(_height > 2*_horizontalBorder);
	Q_ASSERT(_width  < 10000);
	Q_ASSERT(_height < 10000);

	// Reserve enough space in the map for the leds
	_colorsMap.reserve(leds.size());

	const int xOffset      = _verticalBorder;
	const int actualWidth  = _width  - 2 * _verticalBorder;
	const int yOffset      = _horizontalBorder;
	const int actualHeight = _height - 2 * _horizontalBorder;

	size_t	totalCount = 0;
	int     ledCounter = 0;
	QList<int> ledsWithForcedSkippedPixels;

	for (const Led& led : leds)
	{
		// skip leds without area
		if ((led.maxX_frac-led.minX_frac) < 1e-6 || (led.maxY_frac-led.minY_frac) < 1e-6)
		{
			_colorsMap.append(QVector<int>());
			continue;
		}

		// Compute the index boundaries for this led
		// With the axis mapping kept, the borders are only applied along the axis perpendicular to the LED's edge
		LedEdge edge = LedEdge::Undetermined;
		if (_keepAxisMapping)
		{
			edge = classifyLedEdge(led, _width, _height);
		}
		const bool remapX = !_keepAxisMapping || edge != LedEdge::Horizontal;
		const bool remapY = !_keepAxisMapping || edge != LedEdge::Vertical;

		const int ledXOffset      = remapX ? xOffset : 0;
		const int ledActualWidth  = remapX ? actualWidth : _width;
		const int ledYOffset      = remapY ? yOffset : 0;
		const int ledActualHeight = remapY ? actualHeight : _height;

		int minX_idx = ledXOffset + int32_t(qRound(ledActualWidth  * led.minX_frac));
		int maxX_idx = ledXOffset + int32_t(qRound(ledActualWidth  * led.maxX_frac));
		int minY_idx = ledYOffset + int32_t(qRound(ledActualHeight * led.minY_frac));
		int maxY_idx = ledYOffset + int32_t(qRound(ledActualHeight * led.maxY_frac));

		// make sure that the area is at least a single led large
		minX_idx = qMin(minX_idx, ledXOffset + ledActualWidth - 1);
		if (minX_idx == maxX_idx)
		{
			maxX_idx++;
		}
		minY_idx = qMin(minY_idx, ledYOffset + ledActualHeight - 1);
		if (minY_idx == maxY_idx)
		{
			maxY_idx++;
		}

		// Add all the indices in the above defined rectangle to the indices for this led
		const int maxYLedCount = qMin(maxY_idx, ledYOffset + ledActualHeight);
		const int maxXLedCount = qMin(maxX_idx, ledXOffset + ledActualWidth);

		const int realYLedCount = qAbs(maxYLedCount - minY_idx);
		const int realXLedCount = qAbs(maxXLedCount - minX_idx);
		auto totalSize =realYLedCount * realXLedCount;

		_nextPixelCount = reducedPixelSetFactor + 1;
		if (_nextPixelCount == 1 && totalSize > 1600)
		{
			_nextPixelCount = 2;
			ledsWithForcedSkippedPixels.append(ledCounter);
		}

		QVector<int> ledColors;
		ledColors.reserve(totalSize);
		for (int y = minY_idx; y < maxYLedCount; y += _nextPixelCount)
		{
			for (int x = minX_idx; x < maxXLedCount; x += _nextPixelCount)
			{
				// x and y already include the border offsets, so the row stride is the full image width
				ledColors.append(y * _width + x);
			}
		}

		_colorsMap.append(ledColors);
		qCDebug(imageToLedsMap_track) << "-> LED/light [" << ledCounter << "] pixels:" << totalSize << ", Skipping every" << _nextPixelCount << "pixels =>" << _colorsMap.last().size() << "pixels mapped";	

		totalCount += ledColors.size();

		ledCounter++;
	}

	WarningIf(!ledsWithForcedSkippedPixels.isEmpty(), _log,
			  "[%d] LED mapping area(s) have a huge number of pixels to be processed. "
			  "Every %d pixels will be skipped to improve performance. Enable reduced processing to hide this warning.",
			  ledsWithForcedSkippedPixels.size(), _nextPixelCount);

	qCDebug(imageToLedsMap_track) << "LED areas:" << leds.size() << ", #indicies:" << totalCount
								 << ", H-border:" << horizontalBorder << ", V-border:" << verticalBorder << ", Keep axis mapping:" << keepAxisMapping
								  << ", Reduced pixel factor:" << reducedPixelSetFactor << ", Accuracy:" << accuracyLevel
								  << ", Image size:" << width << "x" << height;
}

ImageToLedsMap::~ImageToLedsMap()
{
	TRACK_SCOPE();
}

int ImageToLedsMap::width() const
{
	return _width;
}

int ImageToLedsMap::height() const
{
	return _height;
}

void ImageToLedsMap::setAccuracyLevel (int accuracyLevel)
{
	if (accuracyLevel > 4 )
	{
		Warning(_log, "Accuracy level %d is too high, it will be set to 4", accuracyLevel);
		accuracyLevel = 4;
	}
	//Set cluster number for dominant color advanced
	_clusterCount  = accuracyLevel + 1;

}

