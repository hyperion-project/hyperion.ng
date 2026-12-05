#pragma once

#include <QRect>
#include <utils/Image.h>
#include <vector>

struct VirtualDesktopFrame
{
	QRect geometry;
	const Image<ColorRgb>* image;
};

inline void composeVirtualDesktop(Image<ColorRgb>& destination, const QRect& source,
	const std::vector<VirtualDesktopFrame>& frames)
{
	destination.clear(ColorRgb::BLACK);
	ColorRgb* pixels = destination.memptr();
	for (int y = 0; y < destination.height(); ++y)
	{
		const int desktopY = source.y() + static_cast<int>(((int64_t(2) * y + 1) * source.height()) / (int64_t(2) * destination.height()));
		for (int x = 0; x < destination.width(); ++x)
		{
			const int desktopX = source.x() + static_cast<int>(((int64_t(2) * x + 1) * source.width()) / (int64_t(2) * destination.width()));
			for (const auto& frame : frames)
			{
				if (frame.geometry.contains(desktopX, desktopY))
				{
					const int sx = static_cast<int>(int64_t(desktopX - frame.geometry.x()) * frame.image->width() / frame.geometry.width());
					const int sy = static_cast<int>(int64_t(desktopY - frame.geometry.y()) * frame.image->height() / frame.geometry.height());
					pixels[y * destination.width() + x] = (*frame.image)(sx, sy);
					break;
				}
			}
		}
	}
}
