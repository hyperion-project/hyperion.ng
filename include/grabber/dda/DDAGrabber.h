#pragma once

#include <QObject>
#include <QJsonObject>

#include <grabber/base/Grabber.h>
#include <utils/ColorRgb.h>

#include <d3d11.h>

class DDAGrabberImpl;

class DDAGrabber : public Grabber
{
public:
	DDAGrabber(int display = 0, int cropLeft = 0, int cropRight = 0, int cropTop = 0, int cropBottom = 0);

	virtual ~DDAGrabber();

	///
	/// Captures a single snapshot of the display and writes the data to the given image. The
	/// provided image should have the same dimensions as the configured values (_width and _height)
	///
	/// @param[out] image  The snapped screenshot
	///
	int grabFrame(Image<ColorRgb> &image, bool forceUpdate = false) override;

	///
	/// @brief Apply new width/height values, overwrite Grabber.h implementation
	///
	bool setWidthHeight(int /* width */, int /*height*/) override
	{
		return true;
	}

	///
	/// @brief Apply display index
	///
	bool setDisplayIndex(int index) override;
	void setCropping(int cropLeft, int cropRight, int cropTop, int cropBottom) override;
	/// @brief Discover DDA screens available (for configuration).
	///
	/// @param[in] params Parameters used to overwrite discovery default behaviour
	///
	/// @return A JSON structure holding a list of devices found
	///
	QJsonObject discover(const QJsonObject &params);

	bool resetDeviceAndCapture();

private:
	///
	/// @brief Sets up the input device.
	///
	/// @return Zero, on success (i.e. device is ready), else negative
	///
	bool setupDisplay();

	///
	/// @brief Setup a new capture display, will free the previous one
	/// @return True on success, false if no display is found
	///
	bool restartCapture();
	bool setupVirtualCapture();
	int grabVirtualFrame(Image<ColorRgb>& image);

	///
	/// Validates the cursor settings and report,
	/// if a setting results in that the mouse cursor is part of the capture.
	///
	void validateCursorSettings();

	void computeCropBox(int sourceWidth, int sourceHeight, D3D11_BOX& box) const;

private:
	std::unique_ptr<DDAGrabberImpl> d;
};
