// STL includes
#include <algorithm>

// QT includes
#include <QImage>
#include <QPainter>
#include <QPen>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QVariantMap>

#include <hyperion/ColorAdjustment.h>
#include <hyperion/ImageProcessor.h>

// utils
#include "utils/MemoryTracker.h"
#include "utils/WaitTime.h"
#include <utils/GlobalSignals.h>
#include <utils/JsonUtils.h>
#include <utils/Logger.h>
#include <hyperion/HyperionUtils.h>

// LedDevice includes
#include <leddevice/LedDeviceWrapper.h>

#include <hyperion/LinearColorSmoothing.h>
#include <hyperion/MultiColorAdjustment.h>

#if defined(ENABLE_EFFECTENGINE)
// effect engine includes
#include <effectengine/EffectEngine.h>
#endif

// settingsManagaer
#include <hyperion/SettingsManager.h>

// BGEffectHandler
#include <hyperion/BGEffectHandler.h>

// CaptureControl (Daemon capture)
#include <hyperion/CaptureCont.h>

// Boblight
#if defined(ENABLE_BOBLIGHT_SERVER)
#include <boblightserver/BoblightServer.h>
#endif

Q_LOGGING_CATEGORY(instance_flow, "hyperion.instance.flow");
Q_LOGGING_CATEGORY(instance_update, "hyperion.instance.update");

// Constants
namespace
{
	const double DEFAULT_SKIPPEDUPDATES_LOWERBOUND = {5};           // Report skipped updates only if greater 5%
	constexpr std::chrono::seconds DEFAULT_STATISTICS_INTERVAL{60}; // Generate statistics every 60 seconds
} // End of constants

Hyperion::Hyperion(quint8 instance, QObject* parent)
    : IHyperion(parent)
    , _instIndex(instance)
    , _settingsManager(nullptr)
    , _componentRegister(nullptr)
    , _imageProcessor(nullptr)
    , _raw2ledAdjustment(nullptr)
    , _muxer(nullptr)
    , _ledDeviceWrapper(nullptr)
    , _deviceSmooth(nullptr)
    , _captureCont(nullptr)
    , _BGEffectHandler(nullptr)
#if defined(ENABLE_EFFECTENGINE)
    , _effectEngine(nullptr)
#endif
#if defined(ENABLE_BOBLIGHT_SERVER)
    , _boblightServer(nullptr)
#endif
    , _log(nullptr)
    , _hwLedCount(0)
    , _layoutLedCount(0)
    , _colorOrder("rgb")
    , _statisticsTimer(nullptr)
{
	qRegisterMetaType<ComponentList>("ComponentList");
	qRegisterMetaType<Image<ColorRgb>>("ColorRgbImage");

	QString const subComponent = "I" + QString::number(_instIndex);
	this->setProperty("instance", QVariant::fromValue(subComponent));

	_log = Logger::getInstance("HYPERION", subComponent);
	TRACK_SCOPE_SUBCOMPONENT();
}

Hyperion::~Hyperion()
{
	Debug(_log, "Hyperion instance [%u] is stopping...", _instIndex);
	TRACK_SCOPE_SUBCOMPONENT();
}

void Hyperion::start()
{
	Debug(_log, "Hyperion instance starting...");

	_statisticsTimer.reset(new QTimer());
	_statisticsTimer->setTimerType(Qt::PreciseTimer);
	_statisticsTimer->setInterval(DEFAULT_STATISTICS_INTERVAL.count() * 1000);
	connect(_statisticsTimer.get(), &QTimer::timeout, this, &Hyperion::reportImagesProcessedStatistics);

	_settingsManager.reset(new SettingsManager(_instIndex));

	// link settings changed with the current Hyperion instance
	connect(_settingsManager.get(), &SettingsManager::settingsChanged, this, &Hyperion::settingsChanged);
	// listen for settings updates of this instance (LEDS & COLOR)
	connect(_settingsManager.get(), &SettingsManager::settingsChanged, this, &Hyperion::handleSettingsUpdate);

	_componentRegister = MAKE_TRACKED_SHARED(ComponentRegister, sharedFromThis());
	connect(this, &Hyperion::isSetNewComponentState, _componentRegister.get(), &ComponentRegister::setNewComponentState);

	// get newVideoMode from HyperionIManager
	connect(this, &Hyperion::newVideoMode, this, &Hyperion::handleNewVideoMode);

	// handle hwLedCount
	_hwLedCount = getSetting(settings::DEVICE).object()["hardwareLedCount"].toInt(1);
	_colorOrder = getSetting(settings::DEVICE).object()["colorOrder"].toString("rgb");

	_muxer = MAKE_TRACKED_SHARED(PriorityMuxer, _hwLedCount, this);

	// connect Hyperion::update with Muxer visible priority changes as muxer updates independent
	connect(_muxer.get(), &PriorityMuxer::visiblePriorityChanged, this, &Hyperion::update);
	connect(_muxer.get(), &PriorityMuxer::visiblePriorityChanged, this, &Hyperion::handleSourceAvailability);
	connect(_muxer.get(), &PriorityMuxer::visibleComponentChanged, this, &Hyperion::handleVisibleComponentChanged);

	connect(_muxer.get(), &PriorityMuxer::visiblePriorityChanged, this, &Hyperion::resetImagesProcessedStatistics);
	connect(_muxer.get(), &PriorityMuxer::visibleComponentChanged, this, &Hyperion::resetImagesProcessedStatistics);

	QJsonArray const ledLayout = getSetting(settings::LEDS).array();
	updateLedLayout(ledLayout);
	_ledBuffer = QVector<ColorRgb>(static_cast<size_t>(_hwLedCount), ColorRgb::BLACK);

	// smoothing
	_deviceSmooth = MAKE_TRACKED_SHARED(LinearColorSmoothing, getSetting(settings::SMOOTHING).object(), sharedFromThis());

	connect(this, &Hyperion::settingsChanged, _deviceSmooth.get(), &LinearColorSmoothing::handleSettingsUpdate);
	_deviceSmooth->start();

	// initialize LED-devices
	QJsonObject const ledDeviceSettings = getSetting(settings::DEVICE).object();

	_ledDeviceWrapper = MAKE_TRACKED_SHARED(LedDeviceWrapper, sharedFromThis());
	connect(this, &Hyperion::compStateChangeRequest, _ledDeviceWrapper.get(), &LedDeviceWrapper::handleComponentState);
	connect(this, &Hyperion::ledDeviceData, _ledDeviceWrapper.get(), &LedDeviceWrapper::updateLeds);
	connect(_ledDeviceWrapper.get(), &LedDeviceWrapper::deviceEnabled, this, &Hyperion::handleLedDeviceEnabled);

	if (!_ledDeviceWrapper->createLedDevice(ledDeviceSettings))
	{
		Error(_log, "Failed to create LED device");
	}

	// listen for suspend/resume, idle requests to perform core activation/deactivation actions
	connect(this, &Hyperion::suspendRequest, this, &Hyperion::setSuspend);
	connect(this, &Hyperion::idleRequest, this, &Hyperion::setIdle);

	_muxer->start();

#if defined(ENABLE_EFFECTENGINE)
	// create the effect engine; needs to be initialized after smoothing!
	_effectEngine = MAKE_TRACKED_SHARED(EffectEngine, sharedFromThis());
	connect(_effectEngine.get(), &EffectEngine::effectListUpdated, this, &Hyperion::effectListUpdated);
	connect(this, &Hyperion::stopEffects, _effectEngine.get(), &EffectEngine::stopAllEffects);
#endif
	// initial startup effect
	hyperion::handleInitialEffect(this, getSetting(settings::FGEFFECT).object());

	// handle background effect
	_BGEffectHandler = MAKE_TRACKED_SHARED(BGEffectHandler, sharedFromThis());

	// create the Daemon capture interface
	_captureCont = MAKE_TRACKED_SHARED(CaptureCont, sharedFromThis());
	_captureCont->start();

	// link global signals with the corresponding slots
	connect(GlobalSignals::getInstance(), &GlobalSignals::registerGlobalInput, this, &Hyperion::registerInput);
	connect(GlobalSignals::getInstance(), &GlobalSignals::clearGlobalInput, this, &Hyperion::clear);
	connect(GlobalSignals::getInstance(), &GlobalSignals::setGlobalColor, this, &Hyperion::setColor);
	connect(GlobalSignals::getInstance(), &GlobalSignals::setGlobalImage, this, &Hyperion::setInputImage);

	// if there is no startup / background effect and no sending capture interface we probably want to push once BLACK (as PrioMuxer won't emit a priority change)
	refreshUpdate();

	_statisticsTimer->start();

#if defined(ENABLE_BOBLIGHT_SERVER)
	// boblight, can't live in global scope as it depends on layout
	_boblightServer = MAKE_TRACKED_SHARED(BoblightServer, sharedFromThis(), getSetting(settings::BOBLSERVER));

	connect(this, &Hyperion::settingsChanged, _boblightServer.get(), &BoblightServer::handleSettingsUpdate);
#endif

	// instance initiated, enter thread event loop
	emit started();
}

void Hyperion::stop(const QString name)
{
	Debug(_log, "Hyperion instance [%u] - %s is stopping.", _instIndex, QSTRING_CSTR(name));

	// Stop Background effect first that it does not kick in when other priorities are stopped
	_BGEffectHandler->stop();

	_captureCont->stop();

#if defined(ENABLE_BOBLIGHT_SERVER)
	_boblightServer->stop();
	_boblightServer.clear();
#endif

	// Remove all priorities
	_muxer->clearAll(true);

#if defined(ENABLE_EFFECTENGINE)
	_effectEngine->stopAllEffects();
	_effectEngine.clear();
#endif

	_muxer->stop();
	_deviceSmooth->stop();

	// Trigger instance stopped when the LedDevice signals it has stopped
	connect(_ledDeviceWrapper.get(), &LedDeviceWrapper::isStopped, [this, name]()
	        {
		TRACK_SCOPE_SUBCOMPONENT_CATEGORY(instance_flow) << "LedDeviceWrapper signaled it has stopped for Hyperion instance:" << QSTRING_CSTR(name);
		emit finished(name); });
	_ledDeviceWrapper->stopDevice();
}

void Hyperion::handleSettingsUpdate(settings::type type, const QJsonDocument& config)
{
	if (type == settings::COLOR)
	{

		updateLedColorAdjustment(_layoutLedCount, config.object());
		refreshUpdate();
	}
	else if (type == settings::LEDS)
	{
#if defined(ENABLE_EFFECTENGINE)
		// stop and cache all running effects, as effects depend heavily on LED-layout
		_effectEngine->cacheRunningEffects();
#endif

		updateLedLayout(config.array());

#if defined(ENABLE_EFFECTENGINE)
		// start cached effects
		_effectEngine->startCachedEffects();
#endif

		refreshUpdate();
	}
	else if (type == settings::DEVICE)
	{
		QJsonObject const deviceConfig = config.object();

		// Recreate LED-Device with new configuration
		if (!_ledDeviceWrapper->createLedDevice(deviceConfig))
		{
			Error(_log, "Failed to replace LED device");
			return;
		}
		_hwLedCount = _ledDeviceWrapper->getLedCount();
		_colorOrder = _ledDeviceWrapper->getColorOrder();

		updateLedLayout(getSetting(settings::LEDS).array());
		_ledBuffer.fill(ColorRgb::BLACK, _hwLedCount);
	}
}

void Hyperion::updateLedColorAdjustment(int ledCount, const QJsonObject& colors)
{
	// change in LEDs are also reflected in adjustment
	_raw2ledAdjustment.reset(hyperion::createLedColorsAdjustment(ledCount, colors));
	if (!_raw2ledAdjustment->verifyAdjustments())
	{
		Warning(_log, "At least one LED has no color calibration, please add all LEDs from your LED layout to an 'LED index' field!");
	}
}

void Hyperion::updateLedLayout(const QJsonArray& ledLayout)
{
	_ledString = LedString::createLedString(ledLayout, hyperion::createColorOrder(_colorOrder), _hwLedCount);
	_layoutLedCount = static_cast<int>(_ledString.leds().size());
	_layoutGridSize = hyperion::getLedLayoutGridSize(ledLayout);

	_ledStringColorOrder.clear();
	for (const Led& led : _ledString.leds())
	{
		_ledStringColorOrder.push_back(led.colorOrder);
	}

	updateLedColorAdjustment(_layoutLedCount, getSetting(settings::COLOR).object());

	if (_imageProcessor.isNull())
	{
		_imageProcessor = MAKE_TRACKED_SHARED(ImageProcessor, _ledString, sharedFromThis());
	}
	else
	{
		_imageProcessor->setLedString(_ledString);
	}

	_muxer->updateLedColorsLength(_layoutLedCount);

	if (_layoutLedCount < static_cast<int>(_ledBuffer.size()))
	{
		std::fill(_ledBuffer.begin() + _layoutLedCount, _ledBuffer.end(), ColorRgb{0, 0, 0});
	}
}

QJsonDocument Hyperion::getSetting(settings::type type) const
{
	return _settingsManager->getSetting(type);
}

QPair<bool, QStringList> Hyperion::saveSettings(const QJsonObject& config)
{
	return _settingsManager->saveSettings(config);
}

int Hyperion::getLatchTime() const
{
	return _ledDeviceWrapper->getLatchTime();
}

unsigned Hyperion::addSmoothingConfig(int settlingTime_ms, double ledUpdateFrequency_hz, unsigned updateDelay)
{
	return _deviceSmooth->addConfig(settlingTime_ms, ledUpdateFrequency_hz, updateDelay);
}

unsigned Hyperion::updateSmoothingConfig(unsigned id, int settlingTime_ms, double ledUpdateFrequency_hz, unsigned updateDelay)
{
	return _deviceSmooth->updateConfig(id, settlingTime_ms, ledUpdateFrequency_hz, updateDelay);
}

int Hyperion::getLedCount() const
{
	return _layoutLedCount;
}

void Hyperion::setSourceAutoSelect(bool state)
{
	if (!_muxer.isNull())
	{
		_muxer->setSourceAutoSelectEnabled(state);
	}
}

bool Hyperion::setVisiblePriority(int priority)
{
	if (!_muxer.isNull())
	{
		return _muxer->setPriority(priority);
	}

	return false;
}

bool Hyperion::sourceAutoSelectEnabled() const
{
	if (!_muxer.isNull())
	{
		return _muxer->isSourceAutoSelectEnabled();
	}

	return false;
}

void Hyperion::setNewComponentState(hyperion::Components component, bool state)
{
	TRACK_SCOPE_SUBCOMPONENT_CATEGORY(instance_flow) << "component" << componentToString(component) << "will be set to" << (state ? "ENABLED" : "DISABLED");
	if (_componentRegister.isNull())
	{
		Debug(_log, "ComponentRegister is not initialized, cannot set state for component '%s'", componentToString(component));
	}

	emit isSetNewComponentState(component, state);
}

std::map<hyperion::Components, bool> Hyperion::getAllComponents() const
{
	return _componentRegister->getRegister();
}

int Hyperion::isComponentEnabled(hyperion::Components comp) const
{
	return _componentRegister->isComponentEnabled(comp);
}

void Hyperion::setSuspend(bool isSuspend)
{
	bool const enable = !isSuspend;
	emit compStateChangeRequest(hyperion::COMP_ALL, enable);
}

void Hyperion::setIdle(bool isIdle)
{
	clear(-1);

	bool const enable = !isIdle;
	emit compStateChangeRequestAll(enable, {hyperion::COMP_LEDDEVICE, hyperion::COMP_SMOOTHING});
}

void Hyperion::registerInput(int priority, hyperion::Components component, const QString& origin, const QString& owner, unsigned smooth_cfg)
{
	if (!_muxer.isNull())
	{
		_muxer->registerInput(priority, component, origin, owner, smooth_cfg);
	}
}

bool Hyperion::isClearedEffectInput(int priority) const
{
	// A clear only marks the input; the muxer removes it on its next update. Frames an effect queued before it
	// stopped arrive in between and would make the cleared input endless again. FlatBuffer images pass
	// clearEffect false too, so check the component.
	if (!_muxer->hasPriority(priority))
	{
		return false;
	}
	const PriorityMuxer::InputInfo input = _muxer->getInputInfo(priority);
	return input.componentId == hyperion::COMP_EFFECT && input.timeoutTime_ms == PriorityMuxer::REMOVE_CLEARED_PRIO;
}

bool Hyperion::setInput(int priority, const QVector<ColorRgb>& ledColors, int timeout_ms, bool clearEffect)
{
	if (_muxer.isNull())
	{
		return false;
	}

	if (!clearEffect && isClearedEffectInput(priority))
	{
		return false;
	}

	if (_muxer->setInput(priority, ledColors, timeout_ms))
	{
#if defined(ENABLE_EFFECTENGINE)
		// clear effect if this call does not come from an effect
		if (clearEffect)
		{
			emit channelCleared(priority);
		}
#endif

		// if this priority is visible, update immediately
		if (priority == _muxer->getCurrentPriority())
		{
			update();
		}

		return true;
	}
	return false;
}

bool Hyperion::setInputImage(int priority, const Image<ColorRgb>& image, int64_t timeout_ms, bool clearEffect)
{
	if (_muxer.isNull())
	{
		TRACK_SCOPE_SUBCOMPONENT_CATEGORY(image_track) << "Image [" << image.id() << "] not set, as muxer is null.";
		return false;
	}

	TRACK_SCOPE_SUBCOMPONENT_CATEGORY(image_track) << "Image [" << image.id() << "], priority" << priority << "image id" << image.id() << "timeout" << timeout_ms << "ms";

	if (!_muxer->hasPriority(priority))
	{
		emit GlobalSignals::getInstance() -> globalRegRequired(priority);
		return false;
	}

	if (!clearEffect && isClearedEffectInput(priority))
	{
		return false;
	}

	if (_muxer->setInputImage(priority, image, timeout_ms))
	{
#if defined(ENABLE_EFFECTENGINE)
		// clear effect if this call does not come from an effect
		if (clearEffect)
		{
			emit channelCleared(priority);
		}
#endif

		// if this priority is visible, update immediately
		if (priority == _muxer->getCurrentPriority())
		{
			update();
		}

		return true;
	}
	return false;
}

bool Hyperion::setInputInactive(int priority)
{
	if (!_muxer.isNull())
	{
		return _muxer->setInputInactive(priority);
	}
	return false;
}

void Hyperion::setColor(int priority, const QVector<ColorRgb>& ledColors, int timeout_ms, const QString& origin, bool clearEffects)
{
#if defined(ENABLE_EFFECTENGINE)
	// clear effect if this call does not come from an effect
	if (clearEffects)
	{
		emit channelCleared(priority);
	}
#endif

	// create full led vector from single/multiple colors

	QVector<ColorRgb> newLedColors;
	newLedColors.resize(_layoutLedCount);

	if (!ledColors.isEmpty())
	{
		const int ledCount = _layoutLedCount;
		const auto colorCount = ledColors.size();

		if (colorCount == 1)
		{
			// Special case: single color, fill the entire vector
			newLedColors.fill(ledColors[0]);
		}
		else
		{
			// General case: multiple colors, repeat colors if necessary to fill the entire vector
			for (int i = 0; i < ledCount; ++i)
			{
				newLedColors[i] = ledColors[i % colorCount];
			}
		}
	}
	else
	{
		// no color provided, set all to black
		newLedColors.fill(ColorRgb::BLACK);
	}

	// register color
	registerInput(priority, hyperion::COMP_COLOR, origin);

	// write color to muxer
	setInput(priority, newLedColors, timeout_ms);
}

QStringList Hyperion::getAdjustmentIds() const
{
	return _raw2ledAdjustment->getAdjustmentIds();
}

ColorAdjustment* Hyperion::getAdjustment(const QString& identifier) const
{
	return _raw2ledAdjustment->getAdjustment(identifier);
}

void Hyperion::adjustmentsUpdated()
{
	emit adjustmentChanged();
	refreshUpdate();
}

bool Hyperion::clear(int priority, bool forceClearAll)
{
	if (_muxer.isNull())
	{
		return false;
	}

	bool isCleared = false;
	if (priority < 0)
	{
		_muxer->clearAll(forceClearAll);

#if defined(ENABLE_EFFECTENGINE)
		// send clearall signal to the effect engine
		emit allChannelsCleared();
#endif

		isCleared = true;
	}
	else
	{
#if defined(ENABLE_EFFECTENGINE)
		// send clear signal to the effect engine
		// (outside the check so the effect gets cleared even when the effect is not sending colors)
		emit channelCleared(priority);
#endif

		if (_muxer->clearInput(priority))
		{
			isCleared = true;
		}
	}
	return isCleared;
}

int Hyperion::getCurrentPriority() const
{
	return _muxer.isNull() ? PriorityMuxer::LOWEST_PRIORITY : _muxer->getCurrentPriority();
}

bool Hyperion::isCurrentPriority(int priority) const
{
	return getCurrentPriority() == priority;
}

bool Hyperion::getLedScanParameters(size_t led, double& hscanBegin, double& hscanEnd, double& vscanBegin, double& vscanEnd) const
{
	return !_imageProcessor.isNull() && _imageProcessor->getScanParameters(led, hscanBegin, hscanEnd, vscanBegin, vscanEnd);
}

QList<int> Hyperion::getActivePriorities() const
{
	return !_muxer.isNull() ? _muxer->getPriorities() : QList<int>();
}

Hyperion::InputsMap Hyperion::getPriorityInfo() const
{
	return !_muxer.isNull() ? _muxer->getInputInfo() : InputsMap();
}

Hyperion::InputInfo Hyperion::getPriorityInfo(int priority) const
{
	return !_muxer.isNull() ? _muxer->getInputInfo(priority) : InputInfo();
}

#if defined(ENABLE_EFFECTENGINE)
QList<ActiveEffectDefinition> Hyperion::getActiveEffects() const
{
	return !_effectEngine.isNull() ? _effectEngine->getActiveEffects() : QList<ActiveEffectDefinition>();
}

int Hyperion::setEffect(const QString& effectName, int priority, int timeout, const QString& origin)
{
	return !_effectEngine.isNull() ? _effectEngine->runEffect(effectName, priority, timeout, origin) : -1;
}

int Hyperion::setEffect(const QString& effectName, const QJsonObject& args, int priority, int timeout, const QString& pythonScript, const QString& origin, const QString& imageData)
{
	return !_effectEngine.isNull() ? _effectEngine->runEffect(effectName, args, priority, timeout, pythonScript, origin, 0, imageData) : -1;
}
#endif

void Hyperion::setLedMappingType(int mappingType)
{
	if (mappingType != _imageProcessor->getUserLedMappingType())
	{
		_imageProcessor->setLedMappingType(mappingType);
		emit imageToLedsMappingChanged(mappingType);
	}
}

int Hyperion::getLedMappingType() const
{
	return _imageProcessor.isNull() ? -1 : _imageProcessor->getUserLedMappingType();
}

void Hyperion::setVideoMode(VideoMode mode)
{
	emit videoMode(mode);
}

VideoMode Hyperion::getCurrentVideoMode() const
{
	return _currVideoMode;
}

QString Hyperion::getActiveDeviceType() const
{
	return _ledDeviceWrapper.isNull() ? QString() : _ledDeviceWrapper->getActiveDeviceType();
}

void Hyperion::handleVisibleComponentChanged(hyperion::Components comp)
{
	if (!_imageProcessor.isNull())
	{
		_imageProcessor->setBlackbarDetectDisable(comp == hyperion::COMP_EFFECT);
		_imageProcessor->setHardLedMappingType((comp == hyperion::COMP_EFFECT) ? 0 : -1);
	}
	if (!_raw2ledAdjustment.isNull())
	{
		_raw2ledAdjustment->setBacklightEnabled(comp != hyperion::COMP_COLOR && comp != hyperion::COMP_EFFECT);
	}
}
void Hyperion::handleSourceAvailability(int priority)
{
	if (_muxer.isNull())
	{
		return;
	}

	int const previousPriority = _muxer->getPreviousPriority();

	if (priority == PriorityMuxer::LOWEST_PRIORITY)
	{
		// Keep LED-device on, as background effect will kick-in shortly
		if (!_BGEffectHandler->_isEnabled())
		{
			Debug(_log, "No source left -> Pause output processing and switch LED-Device off");
			emit _ledDeviceWrapper->switchOff();
			_deviceSmooth->setPause(true);
		}
	}
	else
	{
		if (previousPriority == PriorityMuxer::LOWEST_PRIORITY)
		{
			if (_ledDeviceWrapper->isEnabled())
			{
				Debug(_log, "new source available -> LED-Device is enabled, switch LED-device on and resume output processing");
				emit _ledDeviceWrapper->switchOn();
			}
			else
			{
				Debug(_log, "new source available -> LED-Device not enabled, cannot switch on LED-device");
			}
			_deviceSmooth->setPause(false);
		}
	}
}

void Hyperion::handleLedDeviceEnabled()
{
	// Enabling a device switches it on. The lowest priority is always registered, it is no source.
	if (!_muxer.isNull() && !_BGEffectHandler.isNull() && _muxer->getPriorities().size() == 1)
	{
		handleSourceAvailability(PriorityMuxer::LOWEST_PRIORITY);
	}
}

void Hyperion::applyBlacklist(QVector<ColorRgb>& ledColors)
{
	if (_ledString.hasBlackListedLeds())
	{
		for (const auto& id : _ledString.blacklistedLedIds())
		{
			if (id < ledColors.size())
			{
				ledColors[id] = ColorRgb::BLACK;
			}
		}
	}
}

void Hyperion::applyColorOrder(QVector<ColorRgb>& ledColors) const
{
	assert(ledColors.size() >= _ledStringColorOrder.size());

	// Only apply color order for LEDs defined by layout
	for (auto i = 0; i < _ledStringColorOrder.size(); ++i)
	{
		auto& color = ledColors[i];
		// correct the color byte order
		switch (_ledStringColorOrder.at(i))
		{
		case ColorOrder::ORDER_RGB:
			// leave as it is
			break;
		case ColorOrder::ORDER_BGR:
			std::swap(color.red, color.blue);
			break;
		case ColorOrder::ORDER_RBG:
			std::swap(color.green, color.blue);
			break;
		case ColorOrder::ORDER_GRB:
			std::swap(color.red, color.green);
			break;
		case ColorOrder::ORDER_GBR:
			std::swap(color.red, color.green);
			std::swap(color.green, color.blue);
			break;
		case ColorOrder::ORDER_BRG:
			std::swap(color.red, color.blue);
			std::swap(color.green, color.blue);
			break;
		}
	}
}

void Hyperion::writeToLeds()
{
	if (_ledDeviceWrapper->isOn())
	{
		// Smoothing is disabled
		if (!_deviceSmooth->enabled())
		{
			emit ledDeviceData(_ledBuffer);
		}
		else
		{
			// device is enabled, feed smoothing in pause mode to maintain a smooth transition back to smooth mode
			if (!_deviceSmooth->pause())
			{
				_deviceSmooth->updateLedValues(_ledBuffer);
			}
		}
	}
}

void Hyperion::refreshUpdate() const
{
	qCDebug(instance_flow) << "A forced refresh update is requested, waiting for latch time of" << _ledDeviceWrapper->getLatchTime() << "ms before processing.";
	wait(_ledDeviceWrapper->getLatchTime());
	QTimer::singleShot(0, this, &Hyperion::handleForceUpdate);
}

void Hyperion::update()
{
	_totalImagesProcessed++;
	TRACK_SCOPE_SUBCOMPONENT_CATEGORY(instance_update) << "Update output" << (_isUpdatePending.load() ? "will be skipped as another update is pending." : "will be executed.");

	// If an update processing is NOT already scheduled, schedule one.
	if (!_isUpdatePending.exchange(true))
	{
		QTimer::singleShot(0, this, &Hyperion::handleUpdate);
	}
	else
	{
		_imagesSkipped++;
	}

	return; // Return immediately
}

void Hyperion::handleForceUpdate()
{
	_isUpdateQueued.store(true);
	update();
}

void Hyperion::handleUpdate()
{
	do
	{
		_isUpdateQueued.store(false);
		processUpdate();
	} while (_isUpdateQueued.load());

	_isUpdatePending.store(false);
}

void Hyperion::handleBorderdImage(const Image<ColorRgb>& image)
{
	hyperion::BlackBorder currentBorder = _imageProcessor->getCurrentBorder();
	if (currentBorder.unknown || (currentBorder.horizontalSize <= 0 && currentBorder.verticalSize <= 0))
	{
		emit currentImage(image);
		return;
	}

	if (imageProcessor_track_border_crop().isDebugEnabled())
	{
		// Crop the image according to the detected black borders
		const int xOffset = currentBorder.verticalSize;   // left/right border
		const int yOffset = currentBorder.horizontalSize; // top/bottom border
		const int croppedWidth = image.width() - 2 * xOffset;
		const int croppedHeight = image.height() - 2 * yOffset;

		if (croppedWidth <= 0 || croppedHeight <= 0)
		{
			emit currentImage(image);
			return;
		}

		Image<ColorRgb> croppedImage(croppedWidth, croppedHeight);
		for (int y = 0; y < croppedHeight; ++y)
		{
			std::memcpy(croppedImage.memptr() + y * croppedWidth,
			            image.memptr() + (y + yOffset) * image.width() + xOffset,
			            croppedWidth * sizeof(ColorRgb));
		}
		emit currentImage(croppedImage);
		return;
	}

	// Annotate image with borders detected
	// Work on a detached copy so the original 'image' stays untouched
	Image<ColorRgb> debugImage = image;
	QImage qDebugImage = debugImage.toQImage(); // non-const overload -> shares/detaches the copy's buffer

	// horizontalSize crops top/bottom (rows), verticalSize crops left/right (columns)
	const QRect borderRect(
	    currentBorder.verticalSize,
	    currentBorder.horizontalSize,
	    qDebugImage.width() - 2 * currentBorder.verticalSize,
	    qDebugImage.height() - 2 * currentBorder.horizontalSize);

	QPainter painter(&qDebugImage);
	painter.setPen(QPen(Qt::red, 2, Qt::DashLine));
	painter.drawRect(borderRect);
	painter.end();

	// qDebugImage shares the buffer with debugImage, so debugImage is already updated -
	// no explicit conversion back is required.
	emit currentImage(debugImage); // Emit the border-annotated image instead of the plain one
}

void Hyperion::processUpdate()
{
	// Obtain the current priority channel
	const PriorityMuxer::InputInfo& priorityInfo = _muxer->getInputInfo(_muxer->getCurrentPriority());

	// copy image & process OR copy ledColors from muxer
	const Image<ColorRgb>& image = priorityInfo.image;

	QVector<ColorRgb> ledColors;

	if (!image.isNull())
	{
		TRACK_SCOPE_SUBCOMPONENT_CATEGORY(instance_update) << "Process update using image with id" << image.id() << "and resolution" << image.width() << "x" << image.height();
		ledColors = _imageProcessor->process(image);

		if (imageProcessor_track().isDebugEnabled() || imageProcessor_track_border_crop().isDebugEnabled())
		{
			handleBorderdImage(image);
		}
		else
		{
			emit currentImage(image);
		}
	}
	else
	{
		ledColors = priorityInfo.ledColors;
		if (ledColors.empty())
		{
			TRACK_SCOPE_SUBCOMPONENT_CATEGORY(instance_update) << "Empty image and no LED colors provided - skip update";
			return;
		}
	}

	emit rawLedColors(ledColors);
	applyBlacklist(ledColors);

	// Start transformations
	_raw2ledAdjustment->applyAdjustment(ledColors);

	applyColorOrder(ledColors);

	// Copy elements from ledColors to _ledBuffer up to the size of _ledBuffer
	std::copy_n(ledColors.begin(), std::min<qsizetype>(_ledBuffer.size(), ledColors.size()), _ledBuffer.begin());

	writeToLeds();
}

void Hyperion::resetImagesProcessedStatistics()
{
	_totalImagesProcessed.store(0);
	_imagesSkipped.store(0);
	if (_statisticsTimer)
	{
		_statisticsTimer->start();
	}
}

void Hyperion::reportImagesProcessedStatistics()
{
	int total = _totalImagesProcessed.exchange(0);
	int skipped = _imagesSkipped.exchange(0);

	if (total > 0)
	{
		double interval_s = _statisticsTimer->interval() / 1000.0;
		if (interval_s > 0)
		{
			Debug(_log, "Processed %d images in the last %d seconds. Images processed per second: %.2f", total, static_cast<int>(interval_s), total / interval_s);
		}

		double percentage = (double)skipped / total * 100.0;
		if (percentage > DEFAULT_SKIPPEDUPDATES_LOWERBOUND)
		{
			double actual_updates_ps = (total - skipped) / interval_s;
			Warning(_log, "Skipped %d of %d images (%.2f %%) in the last %d seconds. Actual images processed per second: %.2f", skipped, total, percentage, static_cast<int>(interval_s), actual_updates_ps);
		}
	}
}
