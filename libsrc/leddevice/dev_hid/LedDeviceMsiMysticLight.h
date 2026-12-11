#ifndef LEDEVICEMSIMYSTICLIGHT_H
#define LEDEVICEMSIMYSTICLIGHT_H

#include "ProviderHID.h"
#include "MsiMysticLightProtocol.h"

#include <chrono>

///
/// Drives one addressable header of an MSI motherboard through its 185-byte Mystic Light
/// USB HID controller in per-LED mode.
///
class LedDeviceMsiMysticLight : public ProviderHID
{
public:
	explicit LedDeviceMsiMysticLight(const QJsonObject& deviceConfig);

	static LedDevice* construct(const QJsonObject& deviceConfig);

	///
	/// @brief Lists the Mystic Light controllers of supported boards, with the board name and
	/// the maximum LED count of each addressable header the board has.
	///
	QJsonObject discover(const QJsonObject& params) override;

	///
	/// @brief Lights every position of the configured header for a few seconds, every 10th LED red
	/// and every 50th blue, so that the end of the strip shows its LED count. Then the header
	/// returns to the board's own effect.
	///
	void identify(const QJsonObject& params) override;

protected:
	bool init(const QJsonObject& deviceConfig) override;
	int open() override;
	int write(const QVector<ColorRgb>& ledValues) override;

private:
	template<size_t Size>
	bool send(const std::array<uint8_t, Size>& report);

	int fail(const QString& message, bool isRecoverable = true);

	msimysticlight::Config _config{};
	msimysticlight::Settings _boardSettings{};
	QString _output;
	std::chrono::steady_clock::time_point _nextReport{};
};

#endif // LEDEVICEMSIMYSTICLIGHT_H
