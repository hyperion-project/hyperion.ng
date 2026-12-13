#include "UsbRgbController.h"

#include "UsbRgbAsrockPolychrome.h"
#include "UsbRgbAsusAura.h"
#include "UsbRgbGigabyteFusion2.h"
#include "UsbRgbMsiMysticLight.h"

#include <iterator>
#include <thread>

namespace
{
// Estimated currents of a WS2812-type LED: standby, and one channel at full level.
constexpr int IdleCurrentMaPerLed = 1;
constexpr int FullChannelCurrentMa = 20;

// How long the controller has to answer a request.
constexpr int ReplyTimeoutMs = 500;

struct ControllerClass
{
	template<typename Controller>
	static constexpr ControllerClass of()
	{
		return {&Controller::supports,
			[](UsbRgbController::Hid& hid, const UsbRgbController::DeviceId& id) -> std::unique_ptr<UsbRgbController> {
				return std::make_unique<Controller>(hid, id);
			}};
	}

	bool (*supports)(const UsbRgbController::DeviceId&);
	std::unique_ptr<UsbRgbController> (*create)(UsbRgbController::Hid&, const UsbRgbController::DeviceId&);
};

const ControllerClass ControllerClasses[] = {
	ControllerClass::of<UsbRgbMsiMysticLight>(),
	ControllerClass::of<UsbRgbAsusAura>(),
	ControllerClass::of<UsbRgbGigabyteFusion2>(),
	ControllerClass::of<UsbRgbAsrockPolychrome>(),
};
}

UsbRgbController::UsbRgbController(Hid& hid, std::string vendor, std::chrono::milliseconds reportGap)
	: _hid(hid)
	, _vendor(std::move(vendor))
	, _reportGap(reportGap)
{
}

bool UsbRgbController::isSupported(const DeviceId& id)
{
	return std::any_of(std::begin(ControllerClasses), std::end(ControllerClasses),
		[&id](const ControllerClass& controllerClass) { return controllerClass.supports(id); });
}

std::unique_ptr<UsbRgbController> UsbRgbController::create(const DeviceId& id, Hid& hid)
{
	for (const ControllerClass& controllerClass : ControllerClasses)
	{
		if (controllerClass.supports(id))
		{
			return controllerClass.create(hid, id);
		}
	}
	return nullptr;
}

bool UsbRgbController::probe()
{
	_headers.clear();
	if (!readInfo())
	{
		return false;
	}
	if (_headers.empty())
	{
		return fail(_board + " has no addressable header");
	}
	return true;
}

const UsbRgbController::Header* UsbRgbController::findHeader(int number) const
{
	const auto header = std::find_if(_headers.begin(), _headers.end(),
		[number](const Header& candidate) { return candidate.number == number; });
	return header != _headers.end() ? &*header : nullptr;
}

bool UsbRgbController::start(int header, int ledCount)
{
	if (_started)
	{
		return true;
	}

	_header = findHeader(header);
	if (_header == nullptr)
	{
		return fail(_board + " has no addressable header " + std::to_string(header));
	}
	if (ledCount < 1 || ledCount > _header->maxLeds)
	{
		return fail(_header->name + " takes 1 to " + std::to_string(_header->maxLeds) + " LEDs, not " +
			std::to_string(ledCount));
	}
	_ledCount = ledCount;
	_started = enterDirectMode();
	return _started;
}

bool UsbRgbController::write(const std::vector<ColorRgb>& colors)
{
	if (!_started)
	{
		return fail("Per-LED mode is not selected");
	}
	if (colors.size() == static_cast<size_t>(_ledCount))
	{
		return sendColors(colors);
	}
	std::vector<ColorRgb> frame(colors.begin(), colors.begin() + (std::min)(colors.size(), static_cast<size_t>(_ledCount)));
	frame.resize(static_cast<size_t>(_ledCount), ColorRgb{0, 0, 0});
	return sendColors(frame);
}

bool UsbRgbController::stop()
{
	if (!_started)
	{
		return true;
	}
	_started = false;
	return restore();
}

void UsbRgbController::addHeader(int number, std::string name, int maxLeds)
{
	_headers.push_back({number, std::move(name), maxLeds});
}

UsbRgbController::Report UsbRgbController::report(size_t size, std::initializer_list<uint8_t> bytes)
{
	Report report(size);
	std::copy_n(bytes.begin(), (std::min)(bytes.size(), size), report.begin());
	return report;
}

bool UsbRgbController::fail(const std::string& message)
{
	_lastError = message;
	return false;
}

void UsbRgbController::pace()
{
	std::this_thread::sleep_until(_nextReport);
	_nextReport = std::chrono::steady_clock::now() + _reportGap;
}

void UsbRgbController::delayNextReport(std::chrono::milliseconds delay)
{
	_nextReport = (std::max)(_nextReport, std::chrono::steady_clock::now() + delay);
}

bool UsbRgbController::sendFeature(const Report& report, const char* what)
{
	pace();
	if (_hid.sendFeatureReport(report.data(), report.size()) != static_cast<int>(report.size()))
	{
		return fail(std::string("Failed to send ") + what + ": " + _hid.error());
	}
	return true;
}

bool UsbRgbController::getFeature(Report& report, size_t minLength, const char* what)
{
	pace();
	const uint8_t reportId = report.at(0);
	const int length = _hid.getFeatureReport(report.data(), report.size());
	if (length < 0)
	{
		return fail(std::string("Failed to read ") + what + ": " + _hid.error());
	}
	if (static_cast<size_t>(length) < minLength || report[0] != reportId)
	{
		return fail(std::string("Unexpected ") + what + " of " + std::to_string(length) + " bytes");
	}
	return true;
}

bool UsbRgbController::sendOutput(const Report& report, const char* what)
{
	pace();
	if (_hid.write(report.data(), report.size()) != static_cast<int>(report.size()))
	{
		return fail(std::string("Failed to send ") + what + ": " + _hid.error());
	}
	return true;
}

bool UsbRgbController::exchange(const Report& request, Report& reply, const char* what)
{
	if (!sendOutput(request, what))
	{
		return false;
	}
	const int length = _hid.read(reply.data(), reply.size(), ReplyTimeoutMs);
	if (length < 0)
	{
		return fail(std::string("Failed to read the reply to ") + what + ": " + _hid.error());
	}
	if (length == 0)
	{
		return fail(std::string("No reply to ") + what);
	}
	return true;
}

void UsbRgbController::putColors(uint8_t* out, const ColorRgb* colors, size_t count, ChannelOrder order)
{
	for (size_t i = 0; i < count; ++i, out += 3)
	{
		out[order.red] = colors[i].red;
		out[order.green] = colors[i].green;
		out[order.blue] = colors[i].blue;
	}
}

void UsbRgbController::scale(std::vector<ColorRgb>& colors, int brightness, int currentLimitMa)
{
	int64_t numerator = brightness;
	int64_t denominator = 100;
	if (currentLimitMa > 0)
	{
		int64_t channelSum = 0;
		for (const ColorRgb& color : colors)
		{
			channelSum += color.red + color.green + color.blue;
		}

		// Black LEDs still draw standby current. A wide budget also handles large external supplies.
		const int64_t channelBudget = (int64_t{currentLimitMa} - minimumCurrentLimitMa(static_cast<int>(colors.size())))
			* 255 / FullChannelCurrentMa;
		if (channelSum > 0 && brightness * channelSum > 100 * channelBudget)
		{
			numerator = (std::max)(channelBudget, int64_t{0});
			denominator = channelSum;
		}
	}
	if (numerator == denominator)
	{
		return;
	}
	for (ColorRgb& color : colors)
	{
		color.red = static_cast<uint8_t>(color.red * numerator / denominator);
		color.green = static_cast<uint8_t>(color.green * numerator / denominator);
		color.blue = static_cast<uint8_t>(color.blue * numerator / denominator);
	}
}

int UsbRgbController::minimumCurrentLimitMa(int ledCount)
{
	return ledCount * IdleCurrentMaPerLed;
}

std::vector<ColorRgb> UsbRgbController::ruler(int ledCount)
{
	std::vector<ColorRgb> colors;
	colors.reserve(static_cast<size_t>((std::max)(ledCount, 0)));
	for (int position = 1; position <= ledCount; ++position)
	{
		if (position % 50 == 0)
		{
			colors.emplace_back(0, 0, 255);
		}
		else if (position % 10 == 0)
		{
			colors.emplace_back(255, 0, 0);
		}
		else
		{
			colors.emplace_back(24, 24, 24);
		}
	}
	return colors;
}
