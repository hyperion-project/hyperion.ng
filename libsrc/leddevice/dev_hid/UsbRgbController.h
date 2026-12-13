#ifndef USBRGBCONTROLLER_H
#define USBRGBCONTROLLER_H

#include <utils/ColorRgb.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

///
/// Base class of the USB HID lighting controllers that drive the addressable RGB headers of a
/// motherboard. A subclass adds the vendor protocol: which interfaces it supports, the headers a
/// board has, entering per-LED mode, the packet layout and restoring the controller's own state.
///
/// Controllers use neither Qt nor hidapi: they talk to the device through the Hid interface,
/// so that each protocol can be tested without hardware.
///
class UsbRgbController
{
public:
	using Report = std::vector<uint8_t>;

	/// A HID interface, as enumerated.
	struct DeviceId
	{
		uint16_t vendorId = 0;
		uint16_t productId = 0;
		uint16_t usagePage = 0;
		uint16_t usage = 0;
		int interfaceNumber = -1;
		std::wstring serialNumber;
		std::wstring product;
	};

	/// Report I/O of an opened HID interface. Every report starts with its report ID, 0 for
	/// devices without numbered reports. The functions return the bytes transferred or -1.
	class Hid
	{
	public:
		virtual ~Hid() = default;
		virtual int sendFeatureReport(const uint8_t* data, size_t length) = 0;
		virtual int getFeatureReport(uint8_t* data, size_t length) = 0;
		virtual int write(const uint8_t* data, size_t length) = 0;
		virtual int read(uint8_t* data, size_t length, int timeoutMs) = 0;
		virtual std::string error() = 0;
	};

	/// An addressable header of the board.
	struct Header
	{
		int number;        ///< 1-based number, as the board or the vendor's software counts
		std::string name;  ///< Label on the board, or the vendor's name for it
		int maxLeds;       ///< Most LEDs the controller drives on it
	};

	virtual ~UsbRgbController() = default;
	UsbRgbController(const UsbRgbController&) = delete;
	UsbRgbController& operator=(const UsbRgbController&) = delete;

	/// True if a controller class supports the interface. Needs no I/O.
	static bool isSupported(const DeviceId& id);

	/// Creates the controller for a supported interface, or returns nullptr.
	static std::unique_ptr<UsbRgbController> create(const DeviceId& id, Hid& hid);

	/// Reads what the controller offers, without changing its lighting.
	bool probe();

	const std::string& vendor() const { return _vendor; }
	const std::string& board() const { return _board; }
	const std::vector<Header>& headers() const { return _headers; }
	const Header* findHeader(int number) const;

	/// Saves the controller state and switches the header to per-LED mode for the given number
	/// of LEDs. Does nothing if the controller is started already.
	bool start(int header, int ledCount);
	bool isStarted() const { return _started; }

	/// Sends one frame. Missing colors are sent black, surplus ones are dropped.
	bool write(const std::vector<ColorRgb>& colors);

	/// Gives the header back to the state saved by start().
	bool stop();

	const std::string& lastError() const { return _lastError; }

	///
	/// @brief Scales the colors by a brightness and, if a current limit is set, further down so
	/// that the estimated current of the strip stays below it.
	///
	/// @param colors Colors of all LEDs of the header
	/// @param brightness 0 to 100 percent
	/// @param currentLimitMa Estimated current limit, 0 for none
	///
	static void scale(std::vector<ColorRgb>& colors, int brightness, int currentLimitMa);

	/// Lowest current limit accepted for a strip: its standby current.
	static int minimumCurrentLimitMa(int ledCount);

	/// Identification pattern: every 10th LED red, every 50th blue, the others dim white, so the
	/// end of the strip shows its LED count.
	static std::vector<ColorRgb> ruler(int ledCount);

protected:
	///
	/// @param hid Opened interface
	/// @param vendor Vendor name for logs and the discovery
	/// @param reportGap Least time between two reports the controller needs
	///
	UsbRgbController(Hid& hid, std::string vendor, std::chrono::milliseconds reportGap = {});

	/// Fills in the board name and the headers.
	virtual bool readInfo() = 0;
	/// Saves what restore() needs and selects per-LED mode for header() with ledCount() LEDs.
	virtual bool enterDirectMode() = 0;
	/// Sends exactly ledCount() colors.
	virtual bool sendColors(const std::vector<ColorRgb>& colors) = 0;
	/// Gives the header back to the state saved by enterDirectMode().
	virtual bool restore() = 0;

	/// Header selected by start().
	const Header& header() const { return *_header; }
	int ledCount() const { return _ledCount; }

	void setBoard(std::string board) { _board = std::move(board); }
	void addHeader(int number, std::string name, int maxLeds);

	/// A report of the given size that starts with the given bytes, the rest zero.
	static Report report(size_t size, std::initializer_list<uint8_t> bytes);

	/// Records an error for lastError() and returns false.
	bool fail(const std::string& message);

	bool sendFeature(const Report& report, const char* what);
	/// Reads a feature report with the report ID in report[0] into report, at least minLength bytes.
	bool getFeature(Report& report, size_t minLength, const char* what);
	bool sendOutput(const Report& report, const char* what);
	/// Sends an output report and reads the controller's input report in reply.
	bool exchange(const Report& request, Report& reply, const char* what);
	/// Keeps the next report back for some time, for commands the controller needs time for.
	void delayNextReport(std::chrono::milliseconds delay);

	/// Byte positions of the red, green and blue values of an LED.
	struct ChannelOrder
	{
		uint8_t red;
		uint8_t green;
		uint8_t blue;
	};
	static constexpr ChannelOrder Rgb{0, 1, 2};
	static constexpr ChannelOrder Grb{1, 0, 2};

	/// Copies count colors to out, 3 bytes per LED in the given order.
	static void putColors(uint8_t* out, const ColorRgb* colors, size_t count, ChannelOrder order);

	///
	/// @brief Splits the colors into packets of at most perPacket LEDs and calls
	/// send(first, count, isLast) for each, with first as the index of the first LED.
	/// Stops at the first packet that fails.
	///
	template<typename Send>
	static bool forEachPacket(size_t ledCount, size_t perPacket, Send&& send)
	{
		for (size_t first = 0; first < ledCount; first += perPacket)
		{
			const size_t count = (std::min)(perPacket, ledCount - first);
			if (!send(first, count, first + count == ledCount))
			{
				return false;
			}
		}
		return true;
	}

private:
	void pace();

	Hid& _hid;
	std::string _vendor;
	std::string _board;
	std::vector<Header> _headers;
	const Header* _header = nullptr;
	int _ledCount = 0;
	bool _started = false;
	std::string _lastError;
	std::chrono::milliseconds _reportGap;
	std::chrono::steady_clock::time_point _nextReport{};
};

#endif // USBRGBCONTROLLER_H
