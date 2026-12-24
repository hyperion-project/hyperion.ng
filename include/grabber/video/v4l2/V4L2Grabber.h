#pragma once

// stl includes
#include <map>
#include <optional>
#include <vector>

// Qt includes
#include <QElapsedTimer>
#include <QList>
#include <QMap>
#include <QMultiMap>
#include <QObject>
#include <QRectF>
#include <QSocketNotifier>
#include <QStringList>

// util includes
#include <grabber/base/Grabber.h>
#include <grabber/base/GrabberWrapper.h>
#include <utils/Components.h>
#include <utils/PixelFormat.h>
#include <utils/VideoStandard.h>

// decoder thread includes
#include <grabber/video/EncoderThread.h>

// Determine the cmake options
#include <HyperionConfig.h>

#include <events/EventEnum.h>

///
/// Capture class for V4L2 devices
///

class V4L2Grabber : public Grabber
{
	Q_OBJECT

public:
	struct DeviceProperties
	{
		QString name;
		struct InputProperties
		{
			QString inputName;
			QList<VideoStandard> standards;
			struct EncodingProperties
			{
				int width = 0;
				int height = 0;
				QList<int> framerates;
			};
			QMultiMap<PixelFormat, EncodingProperties> encodingFormats;
		};
		QMap<int, InputProperties> inputs;
	};

	struct DeviceControls
	{
		QString property;
		int minValue = 0;
		int maxValue = 0;
		int step = 0;
		int defaultValue = 0;
		int currentValue = 0;
	};

	V4L2Grabber();
	~V4L2Grabber() override;

	static QList<PixelFormat> getSupportedPixelFormats();
	static QStringList getSupportedPixelFormatNames();

	void setDevice(const QString& devicePath, const QString& deviceName);
	bool setInput(int input) override;
	bool setWidthHeight(int width, int height) override;
	void setEncoding(QString enc);
	void setBrightnessContrastSaturationHue(int brightness, int contrast, int saturation, int hue);
	void setControlOverrides(const std::optional<int>& brightness, const std::optional<int>& contrast, const std::optional<int>& saturation, const std::optional<int>& hue);
	void setSignalThreshold(double redSignalThreshold, double greenSignalThreshold, double blueSignalThreshold, int noSignalCounterThreshold = 50);
	void setSignalDetectionOffset(double verticalMin, double horizontalMin, double verticalMax, double horizontalMax);
	void setSignalDetectionEnable(bool enable);
	bool reload(bool force = false);

	QRectF getSignalDetectionOffset() const { return QRectF(_x_frac_min, _y_frac_min, _x_frac_max, _y_frac_max); } // used from hyperion-v4l2

	///
	/// @brief Discover available V4L2 USB devices (for configuration).
	/// @param[in] params Parameters used to overwrite discovery default behaviour
	/// @return A JSON structure holding a list of USB devices found
	///
	QJsonArray discover(const QJsonObject& params);

public slots:
	bool prepare();
	bool start();
	void stop();
	void newThreadFrame(const Image<ColorRgb>& image);

signals:
	void newFrame(const Image<ColorRgb>& image);
	void readError(const char* err);

private slots:
	int read_frame();

private:
	bool init();
	void uninit();
	bool open_device();
	void close_device();
	void init_read(unsigned int buffer_size);
	void init_mmap();
	void init_userp(unsigned int buffer_size);
	void init_device(VideoStandard videoStandard);
	void uninit_device();
	void start_capturing();
	void stop_capturing();
	bool process_image(const void* p, int size);
	int xioctl(int request, void* arg);
	int xioctl(int fileDescriptor, int request, void* arg);

	void throw_exception(const QString& error)
	{
		Error(_log, "Throws error: %s", QSTRING_CSTR(error));
	}

	void throw_errno_exception(const QString& error)
	{
		Error(_log, "Throws error nr: %s", QSTRING_CSTR(QString(error + " error code " + QString::number(errno) + ", " + strerror(errno))));
	}

	enum io_method
	{
		IO_METHOD_READ,
		IO_METHOD_MMAP,
		IO_METHOD_USERPTR
	};

	struct buffer
	{
		void* start;
		size_t length;
	};

	QString _currentDevicePath;
	QString _currentDeviceName;
	EncoderThreadManager* _threadManager;
	QMap<QString, V4L2Grabber::DeviceProperties> _deviceProperties;
	QMap<QString, QList<DeviceControls>> _deviceControls;

	io_method _ioMethod;
	int _fileDescriptor;
	std::vector<buffer> _buffers;

	PixelFormat _pixelFormat;
	PixelFormat _pixelFormatConfig;
	int _lineLength;
	int _frameByteSize;

	QAtomicInt _currentFrame;

	// signal detection
	int _noSignalCounterThreshold;
	ColorRgb _noSignalThresholdColor;
	bool _standbyActivated;
	bool _signalDetectionEnabled;
	bool _signalDetected;
	int _noSignalCounter;
	int _brightness;
	int _contrast;
	int _saturation;
	int _hue;
	bool _applyBrightness = true;
	bool _applyContrast = true;
	bool _applySaturation = true;
	bool _applyHue = true;
	double _x_frac_min;
	double _y_frac_min;
	double _x_frac_max;
	double _y_frac_max;

	QSocketNotifier* _streamNotifier;

	bool _initialized;
	bool _reload;

	QElapsedTimer _frameTimer;

protected:
	void enumVideoCaptureDevices();
	void enumFrameIntervals(QList<int>& framerates, int fileDescriptor, int pixelformat, int width, int height);
};
