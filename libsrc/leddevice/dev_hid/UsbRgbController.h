#ifndef USBRGBCONTROLLER_H
#define USBRGBCONTROLLER_H

#include <utils/ColorRgb.h>
#include <utils/ColorRgbw.h>

#include <QElapsedTimer>
#include <QString>
#include <QVector>

#include <cstdint>
#include <initializer_list>

///
/// Base class of the USB HID lighting controllers that drive the addressable RGB headers of a
/// motherboard. A subclass adds the vendor protocol: which interfaces it supports, the headers a
/// board has, entering per-LED mode, the packet layout and restoring the controller's own state.
///
/// Controllers do not use hidapi: they talk to the device through the Hid interface, so that
/// each protocol can be tested without hardware.
///
class UsbRgbController
{
public:
	using Report = QVector<uint8_t>;

	/// A HID interface, as enumerated.
	struct DeviceId
	{
		uint16_t vendorId = 0;
		uint16_t productId = 0;
		uint16_t usagePage = 0;
		uint16_t usage = 0;
		QString serialNumber;
		QString product;
	};

	/// Report I/O of an opened HID interface. Every report starts with its report ID, 0 for
	/// devices without numbered reports. The functions return the bytes transferred or -1.
	class Hid
	{
	public:
		virtual ~Hid() = default;
		virtual int sendFeatureReport(const Report& report) = 0;
		/// Reads the feature report with the ID in report[0], at most report.size() bytes.
		virtual int getFeatureReport(Report& report) = 0;
		virtual int write(const Report& report) = 0;
		/// Reads an input report, at most report.size() bytes. Returns 0 on a timeout.
		virtual int read(Report& report, int timeoutMs) = 0;
		virtual QString error() = 0;
	};

	/// An addressable header of the board.
	struct Header
	{
		int number;    ///< 1-based number, as the board or the vendor's software counts
		QString name;  ///< Label on the board, or the vendor's name for it
		int maxLeds;   ///< Most RGB LEDs the controller drives on it
	};

	/// The bytes of a strip's LEDs: red, green and blue, or with white as well.
	enum class LedType
	{
		Rgb,
		Rgbw
	};
	/// "RGB" or "RGBW", for messages.
	static QString ledTypeName(LedType ledType);

	virtual ~UsbRgbController() = default;
	UsbRgbController(const UsbRgbController&) = delete;
	UsbRgbController& operator=(const UsbRgbController&) = delete;

	/// True if a controller class supports the interface. Needs no I/O.
	static bool isSupported(const DeviceId& id);

	/// Creates the controller for a supported interface, owned by the caller, or returns nullptr.
	static UsbRgbController* create(const DeviceId& id, Hid& hid);

	/// Reads what the controller offers, without changing its lighting.
	bool probe();

	const QString& vendor() const { return _vendor; }
	const QString& board() const { return _board; }
	const QVector<Header>& headers() const { return _headers; }
	const Header* findHeader(int number) const;

	/// Whether the controller can drive RGBW strips, with 4 bytes per LED.
	virtual bool supportsRgbw() const { return false; }
	/// Most LEDs of the given type on a header, 0 if the controller cannot drive them.
	int maxLeds(const Header& header, LedType ledType) const;

	/// Saves the controller state and switches the header to per-LED mode for the given number
	/// of LEDs. Does nothing if the controller is started already. If stop() is not going to
	/// restore the header, a controller may also end an effect of its own on it.
	bool start(int header, int ledCount, bool restoreLater = true, LedType ledType = LedType::Rgb);
	bool isStarted() const { return _started; }

	/// Sends one frame to an RGB strip. Missing colors are sent black, surplus ones are dropped.
	bool write(const QVector<ColorRgb>& colors);
	/// Sends one frame to an RGBW strip, as write() for RGB.
	bool write(const QVector<ColorRgbw>& colors);

	/// Gives the header back to the state saved by start().
	bool stop();

	const QString& lastError() const { return _lastError; }

	///
	/// @brief Scales the colors by a brightness and, if a current limit is set, further down so
	/// that the estimated current of the strip stays below it.
	///
	/// @param colors Colors of all LEDs of the header
	/// @param brightness 0 to 100 percent
	/// @param currentLimitMa Estimated current limit, 0 for none
	///
	static void scale(QVector<ColorRgb>& colors, int brightness, int currentLimitMa);
	/// Scales the colors of an RGBW strip, as scale() for RGB, with the white LEDs in the current.
	static void scale(QVector<ColorRgbw>& colors, int brightness, int currentLimitMa);

	/// Lowest current limit accepted for a strip: its standby current.
	static int minimumCurrentLimitMa(int ledCount);

	/// Identification pattern: every 10th LED red, every 50th blue, the others dim white, so the
	/// end of the strip shows its LED count.
	static QVector<ColorRgb> ruler(int ledCount);

protected:
	///
	/// @param hid Opened interface
	/// @param vendor Vendor name for logs and the discovery
	/// @param reportGapMs Least time between two reports the controller needs
	///
	UsbRgbController(Hid& hid, const QString& vendor, int reportGapMs = 0);

	/// Fills in the board name and the headers.
	virtual bool readInfo() = 0;
	/// Saves what restore() needs and selects per-LED mode for header() with ledCount() LEDs.
	virtual bool enterDirectMode() = 0;
	/// Sends exactly ledCount() colors.
	virtual bool sendColors(const QVector<ColorRgb>& colors) = 0;
	/// Sends exactly ledCount() colors to an RGBW strip. Only for controllers that support RGBW.
	virtual bool sendRgbwColors(const QVector<ColorRgbw>& colors);
	/// Gives the header back to the state saved by enterDirectMode().
	virtual bool restore() = 0;

	/// Header selected by start().
	const Header& header() const { return _header; }
	int ledCount() const { return _ledCount; }
	LedType ledType() const { return _ledType; }
	/// Whether stop() is going to restore the header, as given to start().
	bool restoreLater() const { return _restoreLater; }

	void setBoard(const QString& board) { _board = board; }
	void addHeader(int number, const QString& name, int maxLeds);

	/// A report of the given size that starts with the given bytes, the rest zero.
	static Report report(int size, std::initializer_list<uint8_t> bytes);
	/// The text of up to maxLength bytes at offset, up to the first zero byte.
	static QString text(const Report& report, int offset, int maxLength);

	/// Records an error for lastError() and returns false.
	bool fail(const QString& message);

	bool sendFeature(const Report& report, const char* what);
	/// Reads a feature report with the report ID in report[0] into report, at least minLength bytes.
	bool getFeature(Report& report, int minLength, const char* what);
	bool sendOutput(const Report& report, const char* what);
	/// Sends an output report and reads the controller's input report in reply.
	bool exchange(const Report& request, Report& reply, const char* what);
	/// Drops the input reports that wait to be read, so the next read gets the reply to the next request.
	/// Other programs' requests are answered to every open handle on Windows.
	void discardInput();
	/// Keeps the next report back for some time, for commands the controller needs time for.
	void delayNextReport(int delayMs);

	/// Bytes per LED of an RGB and of an RGBW strip.
	static constexpr int RgbBytes = 3;
	static constexpr int RgbwBytes = 4;

	/// Byte positions of the red, green and blue values of an LED.
	struct ChannelOrder
	{
		uint8_t red;
		uint8_t green;
		uint8_t blue;
	};
	static constexpr ChannelOrder Rgb{0, 1, 2};
	static constexpr ChannelOrder Grb{1, 0, 2};

	/// Copies count colors, from colors[first] on, to out at offset, 3 bytes per LED in the given order.
	static void putColors(Report& out, int offset, const QVector<ColorRgb>& colors, int first, int count, ChannelOrder order);
	/// Copies count colors as putColors() for RGB, 4 bytes per LED with white after the colors.
	static void putColors(Report& out, int offset, const QVector<ColorRgbw>& colors, int first, int count, ChannelOrder order);

	///
	/// @brief Splits a number of LEDs, or of bytes, into packets of at most perPacket and calls
	/// send(first, count, isLast) for each, with first as the index of the first one.
	/// Stops at the first packet that fails.
	///
	template<typename Send>
	static bool forEachPacket(int total, int perPacket, Send&& send)
	{
		for (int first = 0; first < total; first += perPacket)
		{
			const int count = qMin(perPacket, total - first);
			if (!send(first, count, first + count == total))
			{
				return false;
			}
		}
		return true;
	}

private:
	void pace();

	Hid& _hid;
	QString _vendor;
	QString _board;
	QVector<Header> _headers;
	Header _header{};
	int _ledCount = 0;
	LedType _ledType = LedType::Rgb;
	bool _restoreLater = true;
	bool _started = false;
	QString _lastError;
	int _reportGapMs;
	QElapsedTimer _clock;
	qint64 _nextReportNs = 0;
};

#endif // USBRGBCONTROLLER_H
