#ifndef USBRGBASROCKPOLYCHROME_H
#define USBRGBASROCKPOLYCHROME_H

#include "UsbRgbController.h"

#include <array>

///
/// ASRock Polychrome USB controllers, as documented by OpenRGB's PolychromeUSBController.
/// Drives the addressable headers in direct ("Chroma Connect") mode. Older boards with an
/// SMBus controller are not covered.
///
class UsbRgbAsrockPolychrome : public UsbRgbController
{
public:
	UsbRgbAsrockPolychrome(Hid& hid, const DeviceId& id);

	static bool supports(const DeviceId& id);

protected:
	bool readInfo() override;
	bool enterDirectMode() override;
	bool sendColors(const std::vector<ColorRgb>& colors) override;
	bool restore() override;

private:
	using ZoneSizes = std::array<uint8_t, 8>;

	bool request(std::initializer_list<uint8_t> bytes, Report& reply, const char* what);
	bool writeConfig(uint8_t config, const uint8_t* values, size_t count, const char* what);
	bool isPresent(size_t zone) const;
	uint8_t zone() const;

	std::string _product;
	ZoneSizes _zoneSizes{};
	uint8_t _rgSwap = 0;
	uint8_t _presentZones = 0;
	std::array<uint8_t, 5> _savedZone{};
};

#endif // USBRGBASROCKPOLYCHROME_H
