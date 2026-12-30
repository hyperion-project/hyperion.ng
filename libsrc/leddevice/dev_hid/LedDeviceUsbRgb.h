#ifndef LEDEVICEUSBRGB_H
#define LEDEVICEUSBRGB_H

#include "ProviderHID.h"
#include "UsbRgbController.h"

#include <utils/RgbToRgbw.h>

#include <QScopedPointer>

///
/// Drives one addressable header of a motherboard through its USB HID lighting controller in
/// per-LED mode. The vendor protocols are implemented by the UsbRgbController subclasses.
///
class LedDeviceUsbRgb : public ProviderHID
{
public:
	explicit LedDeviceUsbRgb(const QJsonObject& deviceConfig);
	~LedDeviceUsbRgb() override;

	static LedDevice* construct(const QJsonObject& deviceConfig);

	///
	/// @brief Lists the supported controllers with vendor, board and the addressable headers,
	/// each with its number, name and maximum LED count, also for RGBW LEDs if the controller
	/// supports them. A controller that cannot be used, for example for lack of access rights,
	/// is listed with its vendor and an error instead.
	///
	QJsonObject discover(const QJsonObject& params) override;

	///
	/// @brief Lights every position of the configured header for a few seconds, every 10th LED
	/// red and every 50th blue, so that the end of the strip shows its LED count. Then the
	/// controller returns to its previous state.
	///
	void identify(const QJsonObject& params) override;

protected:
	bool init(const QJsonObject& deviceConfig) override;
	int open() override;
	int close() override;
	int write(const QVector<ColorRgb>& ledValues) override;

	/// Saves the controller state and selects per-LED mode.
	bool powerOn() override;
	/// Gives the header back to the controller's own effect.
	bool restoreState() override;

private:
	/// @param message By value: close() deletes the controller, which holds its last error.
	int fail(QString message, bool isRecoverable = true);
	UsbRgbController::LedType ledType() const;
	/// Scales the colors, converts them for an RGBW strip and sends them.
	bool sendFrame(const QVector<ColorRgb>& colors);

	QString _output;
	int _header = 1;
	int _brightness = 100;
	int _currentLimitMa = 0;
	/// WHITE_OFF for an RGB strip, else how an RGBW strip gets its white value.
	RGBW::WhiteAlgorithm _whiteAlgorithm = RGBW::WhiteAlgorithm::WHITE_OFF;
	int _whiteTemperature = ColorTemperature::DEFAULT;
	/// Set once a controller was opened: if it is lost, a USB reset or resume brings it back.
	bool _wasOpened = false;
	/// Last frame to show, unscaled, sent again after a reopen as the picture may not change.
	QVector<ColorRgb> _lastFrame;
	QScopedPointer<UsbRgbController::Hid> _hid;
	QScopedPointer<UsbRgbController> _controller;
};

#endif // LEDEVICEUSBRGB_H
