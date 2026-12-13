#ifndef USBRGBASROCKPOLYCHROME_H
#define USBRGBASROCKPOLYCHROME_H

#include "UsbRgbController.h"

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
	bool sendColors(const QVector<ColorRgb>& colors) override;
	bool restore() override;

private:
	bool request(std::initializer_list<uint8_t> bytes, Report& reply, const char* what);
	bool writeConfig(uint8_t config, const Report& values, const char* what);
	bool isPresent(int zone) const;
	uint8_t zone() const;

	QString _product;
	/// LED count setting of each zone
	Report _zoneSizes;
	uint8_t _rgSwap = 0;
	uint8_t _presentZones = 0;
	/// Mode, the three color bytes and the speed of the zone before start()
	Report _savedZone;
};

#endif // USBRGBASROCKPOLYCHROME_H
