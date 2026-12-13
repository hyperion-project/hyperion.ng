#ifndef USBRGBMSIMYSTICLIGHT_H
#define USBRGBMSIMYSTICLIGHT_H

#include "UsbRgbController.h"

#include <string_view>

///
/// MSI Mystic Light controllers with a 185-byte settings report, as documented by OpenRGB's
/// MSIMotherboard185Controller. Drives JRAINBOW1/2 (JARGB_V2_1/2 on newer boards) in per-LED mode.
///
class UsbRgbMsiMysticLight : public UsbRgbController
{
public:
	UsbRgbMsiMysticLight(Hid& hid, const DeviceId& id);

	static bool supports(const DeviceId& id);

	/// The board ID is the product ID, or for the common IDs the first four hex digits of the
	/// serial number. Returns 0 for any other device.
	static uint16_t boardId(uint16_t vendorId, uint16_t productId, std::wstring_view serialNumber);

protected:
	bool readInfo() override;
	bool enterDirectMode() override;
	bool sendColors(const std::vector<ColorRgb>& colors) override;
	bool restore() override;

private:
	Report blackFrame() const;

	uint16_t _boardId;
	Report _savedSettings;
};

#endif // USBRGBMSIMYSTICLIGHT_H
