
#include "OsxWrapper.h"

OsxWrapper::OsxWrapper( int updateRate_Hz,
						int display,
						int pixelDecimation,
						int cropLeft, int cropRight,
						int cropTop, int cropBottom
						) :
	  _timer(this),
	  _grabber(display)
{
	_grabber.setFramerate(updateRate_Hz);
	_grabber.setCropping(cropLeft, cropRight, cropTop, cropBottom);
	_grabber.setPixelDecimation(pixelDecimation);

	_timer.setTimerType(Qt::PreciseTimer);
	_timer.setSingleShot(false);
	_timer.setInterval(_grabber.getUpdateInterval());

	// Connect capturing to the timeout signal of the timer
	connect(&_timer, SIGNAL(timeout()), this, SLOT(capture()));
}

const Image<ColorRgb> & OsxWrapper::getScreenshot()
{
	if (!grab())
	{
		// Callers detect a failed capture by the null image
		_screenshot = Image<ColorRgb>();
	}
	return _screenshot;
}

bool OsxWrapper::screenInit()
{
	return _grabber.setupDisplay();
}

void OsxWrapper::start()
{
	_timer.start();
}

void OsxWrapper::stop()
{
	_timer.stop();
}

bool OsxWrapper::grab()
{
	// The grabber requires a non-null image; the resampler determines the actual output size.
	if (_screenshot.isNull())
	{
		_screenshot.resize(1, 1);
	}

	// No frame is available until the capture stream delivers one, and cropping can leave nothing
	// to send; the server rejects empty images
	return _grabber.grabFrame(_screenshot) == 0 && !_screenshot.isNull();
}

void OsxWrapper::capture()
{
	if (grab())
	{
		emit sig_screenshot(_screenshot);
	}
}

void OsxWrapper::setVideoMode(VideoMode mode)
{
	_grabber.setVideoMode(mode);
}

