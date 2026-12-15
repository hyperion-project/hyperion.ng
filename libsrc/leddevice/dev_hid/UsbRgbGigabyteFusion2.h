#ifndef USBRGBGIGABYTEFUSION2_H
#define USBRGBGIGABYTEFUSION2_H

#include "UsbRgbController.h"

///
/// Gigabyte RGB Fusion 2 USB controllers (ITE IT8297, IT5702, IT5711), as documented by OpenRGB's
/// RGBFusion2USBController. Drives the D_LED headers in per-LED mode.
///
class UsbRgbGigabyteFusion2 : public UsbRgbController
{
public:
	UsbRgbGigabyteFusion2(Hid& hid, const DeviceId& id);

	static bool supports(const DeviceId& id);

protected:
	bool readInfo() override;
	bool enterDirectMode() override;
	bool sendColors(const QVector<ColorRgb>& colors) override;
	bool restore() override;

private:
	bool command(std::initializer_list<uint8_t> bytes, const char* what);
	bool readReport(uint8_t command, Report& report, const char* what);
	bool sendLedCounts(const Report& codes);
	/// Sets the built-in effect of the header with the given index to static black.
	bool endHeaderEffect(int index);
	bool applyEffects();

	uint16_t _productId;
	uint8_t _supportFlags = 0;
	/// LED count settings, two headers per byte
	Report _ledCountCodes;
	QVector<ChannelOrder> _channelOrders;
};

#endif // USBRGBGIGABYTEFUSION2_H
