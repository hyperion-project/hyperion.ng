#ifndef USBRGBASUSAURA_H
#define USBRGBASUSAURA_H

#include "UsbRgbController.h"

///
/// ASUS Aura USB motherboard controllers, as documented by OpenRGB's AuraMainboardController.
/// Drives the addressable headers in direct mode. The controller cannot report its current
/// effect, so a restore leaves the header dark until the board or Armoury Crate sets one again.
///
class UsbRgbAsusAura : public UsbRgbController
{
public:
	UsbRgbAsusAura(Hid& hid, const DeviceId& id);

	static bool supports(const DeviceId& id);

protected:
	bool readInfo() override;
	bool enterDirectMode() override;
	bool sendColors(const std::vector<ColorRgb>& colors) override;
	bool restore() override;

private:
	bool request(uint8_t command, uint8_t replyCode, Report& reply, const char* what);

	uint8_t _firstEffectChannel = 0;
};

#endif // USBRGBASUSAURA_H
