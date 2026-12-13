#ifndef USBRGBGIGABYTEFUSION2_H
#define USBRGBGIGABYTEFUSION2_H

#include "UsbRgbController.h"

#include <array>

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
	bool sendColors(const std::vector<ColorRgb>& colors) override;
	bool restore() override;

private:
	bool command(std::initializer_list<uint8_t> bytes, const char* what);
	bool readReport(uint8_t command, Report& report, const char* what);
	bool sendLedCounts(const std::array<uint8_t, 3>& codes);

	uint16_t _productId;
	uint8_t _supportFlags = 0;
	std::array<uint8_t, 3> _ledCountCodes{};
	std::array<ChannelOrder, 4> _channelOrders{};
};

#endif // USBRGBGIGABYTEFUSION2_H
