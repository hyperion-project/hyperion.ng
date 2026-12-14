#include "hyperion/ImageProcessor.h"
#include <db/DBConfigManager.h>
#include <api/JsonInfo.h>
#include <api/API.h>

#include <utils/ColorSys.h>
#include <leddevice/LedDeviceWrapper.h>
#include <utils/SysInfo.h>
#include <events/OsEventHandler.h>
#include <hyperion/AuthManager.h>
#include <QCoreApplication>
#include <QApplication>
#include <QHostInfo>

#include <HyperionConfig.h> // Required to determine the cmake options

#include <grabber/base/GrabberWrapper.h>
#include <grabber/GrabberConfig.h>

#if defined(ENABLE_EFFECTENGINE)
#include <effectengine/EffectFileHandler.h>
#endif

QJsonObject JsonInfo::getInfo(const QSharedPointer<Hyperion>& hyperionInstance, QSharedPointer<Logger> log)
{
	QJsonObject info {};

	// Global information
	info["ledDevices"] = JsonInfo::getAvailableLedDevices();
	info["cec"] = JsonInfo::getCecInfo();
	info["services"] = JsonInfo::getServices();
	info["instance"] = JsonInfo::getInstanceInfo();
	info["effects"] = JsonInfo::getEffects();

	// Global/Instance specific information
	info["grabbers"] = JsonInfo::getGrabbers(hyperionInstance);
	info["components"] = JsonInfo::getComponents(hyperionInstance);

	// Instance specific information
	info["priorities"] = JsonInfo::getPrioritiestInfo(hyperionInstance);
	info["adjustment"] = JsonInfo::getAdjustmentInfo(hyperionInstance, log);
	info["activeLedColor"] = JsonInfo::getActiveColors(hyperionInstance);
#if defined(ENABLE_EFFECTENGINE)
	info["activeEffects"] = JsonInfo::getActiveEffects(hyperionInstance);
#endif
	if (!hyperionInstance.isNull())
	{
		info["priorities_autoselect"] = hyperionInstance->sourceAutoSelectEnabled();
		info["videomode"] = QString(videoMode2String(hyperionInstance->getCurrentVideoMode()));
		info["imageToLedMappingType"] = ImageProcessor::mappingTypeToStr(hyperionInstance->getLedMappingType());
		info["leds"] = hyperionInstance->getSetting(settings::LEDS).array();
	}
	else
	{
		info["priorities_autoselect"] = false;
		info["videomode"] = QString(videoMode2String(VideoMode::VIDEO_2D));
		info["imageToLedMappingType"] = ImageProcessor::mappingTypeToStr(0);
		info["leds"] = QJsonArray();
	}

	// BEGIN | The following entries are deprecated but used to ensure backward compatibility with hyperionInstance Classic or up to hyperionInstance 2.0.16
	info["hostname"] = QHostInfo::localHostName();
	info["transform"] = JsonInfo::getTransformationInfo(hyperionInstance);
	return info;
}

QJsonArray JsonInfo::getAdjustmentInfo(const QSharedPointer<Hyperion>& hyperionInstance, QSharedPointer<Logger> log)
{
	if (hyperionInstance.isNull())
	{
		return QJsonArray();
	}

	QJsonArray adjustmentArray;
	for (const QString &adjustmentId : hyperionInstance->getAdjustmentIds())
	{
		const ColorAdjustment *colorAdjustment = hyperionInstance->getAdjustment(adjustmentId);
		if (colorAdjustment == nullptr)
		{
			Error(log, "Incorrect color adjustment id: %s", QSTRING_CSTR(adjustmentId));
			continue;
		}

		QJsonObject adjustment;
		adjustment["id"] = adjustmentId;

		QJsonArray whiteAdjust;
		whiteAdjust.append(colorAdjustment->_rgbWhiteAdjustment.getAdjustmentR());
		whiteAdjust.append(colorAdjustment->_rgbWhiteAdjustment.getAdjustmentG());
		whiteAdjust.append(colorAdjustment->_rgbWhiteAdjustment.getAdjustmentB());
		adjustment.insert("white", whiteAdjust);

		QJsonArray redAdjust;
		redAdjust.append(colorAdjustment->_rgbRedAdjustment.getAdjustmentR());
		redAdjust.append(colorAdjustment->_rgbRedAdjustment.getAdjustmentG());
		redAdjust.append(colorAdjustment->_rgbRedAdjustment.getAdjustmentB());
		adjustment.insert("red", redAdjust);

		QJsonArray greenAdjust;
		greenAdjust.append(colorAdjustment->_rgbGreenAdjustment.getAdjustmentR());
		greenAdjust.append(colorAdjustment->_rgbGreenAdjustment.getAdjustmentG());
		greenAdjust.append(colorAdjustment->_rgbGreenAdjustment.getAdjustmentB());
		adjustment.insert("green", greenAdjust);

		QJsonArray blueAdjust;
		blueAdjust.append(colorAdjustment->_rgbBlueAdjustment.getAdjustmentR());
		blueAdjust.append(colorAdjustment->_rgbBlueAdjustment.getAdjustmentG());
		blueAdjust.append(colorAdjustment->_rgbBlueAdjustment.getAdjustmentB());
		adjustment.insert("blue", blueAdjust);

		QJsonArray cyanAdjust;
		cyanAdjust.append(colorAdjustment->_rgbCyanAdjustment.getAdjustmentR());
		cyanAdjust.append(colorAdjustment->_rgbCyanAdjustment.getAdjustmentG());
		cyanAdjust.append(colorAdjustment->_rgbCyanAdjustment.getAdjustmentB());
		adjustment.insert("cyan", cyanAdjust);

		QJsonArray magentaAdjust;
		magentaAdjust.append(colorAdjustment->_rgbMagentaAdjustment.getAdjustmentR());
		magentaAdjust.append(colorAdjustment->_rgbMagentaAdjustment.getAdjustmentG());
		magentaAdjust.append(colorAdjustment->_rgbMagentaAdjustment.getAdjustmentB());
		adjustment.insert("magenta", magentaAdjust);

		QJsonArray yellowAdjust;
		yellowAdjust.append(colorAdjustment->_rgbYellowAdjustment.getAdjustmentR());
		yellowAdjust.append(colorAdjustment->_rgbYellowAdjustment.getAdjustmentG());
		yellowAdjust.append(colorAdjustment->_rgbYellowAdjustment.getAdjustmentB());
		adjustment.insert("yellow", yellowAdjust);

		adjustment["backlightThreshold"] = colorAdjustment->_rgbTransform.getBacklightThreshold();
		adjustment["backlightColored"] = colorAdjustment->_rgbTransform.getBacklightColored();
		adjustment["turnOnThreshold"] = colorAdjustment->_rgbTransform.getTurnOnThreshold();
		adjustment["turnOffThreshold"] = colorAdjustment->_rgbTransform.getTurnOffThreshold();
		adjustment["brightness"] = colorAdjustment->_rgbTransform.getBrightness();
		adjustment["brightnessCompensation"] = colorAdjustment->_rgbTransform.getBrightnessCompensation();
		adjustment["gammaRed"] = colorAdjustment->_rgbTransform.getGammaR();
		adjustment["gammaGreen"] = colorAdjustment->_rgbTransform.getGammaG();
		adjustment["gammaBlue"] = colorAdjustment->_rgbTransform.getGammaB();

		adjustment["saturationGain"] = colorAdjustment->_okhsvTransform.getSaturationGain();
		adjustment["brightnessGain"] = colorAdjustment->_okhsvTransform.getBrightnessGain();

		adjustment["temperature"] = colorAdjustment->_rgbTransform.getTemperature();

		adjustmentArray.append(adjustment);
	}
	return adjustmentArray;
}

QJsonArray JsonInfo::getPrioritiestInfo(const QSharedPointer<Hyperion>& hyperionInstance)
{
	if (hyperionInstance.isNull())
	{
		return QJsonArray();
	}

	return getPrioritiestInfo(hyperionInstance->getCurrentPriority(), hyperionInstance->getPriorityInfo());
}

QJsonArray JsonInfo::getPrioritiestInfo(int currentPriority, const PriorityMuxer::InputsMap& activeInputs)
{
	QJsonArray priorities;
	int64_t now = QDateTime::currentMSecsSinceEpoch();

	QList<int> activePriorities = activeInputs.keys();
	activePriorities.removeAll(PriorityMuxer::LOWEST_PRIORITY);

	for(int priority : std::as_const(activePriorities))
	{
		const PriorityMuxer::InputInfo priorityInfo = activeInputs.value(priority);

		QJsonObject item;
		item["priority"] = priority;

		if (priorityInfo.timeoutTime_ms > 0 )
		{
			item["duration_ms"] = int(priorityInfo.timeoutTime_ms - now);
		}

		// owner has optional informations to the component
		if (!priorityInfo.owner.isEmpty())
		{
			item["owner"] = priorityInfo.owner;
		}

		item["componentId"] = QString(hyperion::componentToIdString(priorityInfo.componentId));
		item["origin"] = priorityInfo.origin;
		item["active"] = (priorityInfo.timeoutTime_ms >= -1);
		item["visible"] = (priority == currentPriority);

		if (priorityInfo.componentId == hyperion::COMP_COLOR && !priorityInfo.ledColors.empty())
		{
			QJsonObject LEDcolor;

			// add RGB Value to Array
			QJsonArray RGBValue;
			RGBValue.append(priorityInfo.ledColors.begin()->red);
			RGBValue.append(priorityInfo.ledColors.begin()->green);
			RGBValue.append(priorityInfo.ledColors.begin()->blue);
			LEDcolor.insert("RGB", RGBValue);

			uint16_t Hue;
			float Saturation;
			float Luminace;

			// add HSL Value to Array
			QJsonArray HSLValue;
			ColorSys::rgb2hsl(priorityInfo.ledColors.begin()->red,
							  priorityInfo.ledColors.begin()->green,
							  priorityInfo.ledColors.begin()->blue,
							  Hue, Saturation, Luminace);

			HSLValue.append(static_cast<double>(Hue));
			HSLValue.append(static_cast<double>(Saturation));
			HSLValue.append(static_cast<double>(Luminace));
			LEDcolor.insert("HSL", HSLValue);

			item["value"] = LEDcolor;
		}

		(priority == currentPriority)
				? priorities.prepend(item)
				: priorities.append(item);
	}
	return priorities;
}

QJsonArray JsonInfo::getEffects()
{
	QJsonArray effects;
#if defined(ENABLE_EFFECTENGINE)
	if (auto fh = EffectFileHandler::getInstanceWeak().toStrongRef())
	{
		const QList<EffectDefinition> effectsDefinitions = fh->getEffects();
		for (const EffectDefinition &effectDefinition : effectsDefinitions)
		{
			QJsonObject effect;
			effect["name"] = effectDefinition.name;
			effect["file"] = effectDefinition.file;
			effect["script"] = effectDefinition.script;
			effect["args"] = effectDefinition.args;
			effects.append(effect);
		}
	}
#endif
	return effects;
}

QJsonArray JsonInfo::getEffectSchemas()
{
	QJsonArray schemaList;
#if defined(ENABLE_EFFECTENGINE)
	if (auto fh = EffectFileHandler::getInstanceWeak().toStrongRef())
	{
		const QList<EffectSchema>& effectsSchemas = fh->getEffectSchemas();
		for (const EffectSchema& effectSchema : effectsSchemas)
		{
			QJsonObject schema;
			schema.insert("script", effectSchema.pyFile);
			schema.insert("schemaLocation", effectSchema.schemaFile);
			schema.insert("schemaContent", effectSchema.pySchema);
			if (effectSchema.pyFile.startsWith(':'))
			{
				schema.insert("type", "system");
			}
			else
			{
				schema.insert("type", "custom");
			}
			schemaList.append(schema);
		}
	}
#endif
	return schemaList;
}

QJsonObject JsonInfo::getAvailableLedDevices()
{
	// get available led devices
	QJsonObject ledDevices;

	QStringList const ledDeviceNames = LedDeviceWrapper::getDeviceMap().keys();
	ledDevices["available"] = QJsonArray::fromStringList(ledDeviceNames);

	return ledDevices;
}

QJsonArray JsonInfo::getAvailableScreenGrabbers()
{
	QJsonArray availableScreenGrabbers;
	for (const auto& grabber : GrabberWrapper::availableGrabbers(GrabberTypeFilter::SCREEN))
	{
		availableScreenGrabbers.append(grabber);
	}
	return availableScreenGrabbers;
}

QJsonArray JsonInfo::getAvailableVideoGrabbers()
{
	QJsonArray availableVideoGrabbers;
	for (const auto& grabber : GrabberWrapper::availableGrabbers(GrabberTypeFilter::VIDEO))
	{
		availableVideoGrabbers.append(grabber);
	}
	return availableVideoGrabbers;
}
QJsonArray JsonInfo::getAvailableAudioGrabbers()
{
	QJsonArray availableAudioGrabbers;
	for (const auto& grabber : GrabberWrapper::availableGrabbers(GrabberTypeFilter::AUDIO))
	{
		availableAudioGrabbers.append(grabber);
	}
	return availableAudioGrabbers;
}

QJsonObject JsonInfo::getGrabbers(const QSharedPointer<Hyperion>& hyperionInstance)
{
	QJsonObject grabbers;

	quint8 idx { NO_INSTANCE_ID };
	if (!hyperionInstance.isNull())
	{
		idx = hyperionInstance->getInstanceIndex();
	}

	// SCREEN
	QJsonObject screenGrabbers;
	if (GrabberWrapper::getInstance() != nullptr)
	{
		const QStringList activeGrabbers = GrabberWrapper::getInstance()->getActive(idx, GrabberTypeFilter::SCREEN);
		QJsonArray activeGrabberNames;
		for (const auto& grabberName : activeGrabbers)
		{
			activeGrabberNames.append(grabberName);
		}

		screenGrabbers["active"] = activeGrabberNames;
	}
	screenGrabbers["available"] = getAvailableScreenGrabbers();

	// VIDEO
	QJsonObject videoGrabbers;
	if (GrabberWrapper::getInstance() != nullptr)
	{
		const QStringList activeGrabbers = GrabberWrapper::getInstance()->getActive(idx, GrabberTypeFilter::VIDEO);
		QJsonArray activeGrabberNames;
		for (const auto& grabberName : activeGrabbers)
		{
			activeGrabberNames.append(grabberName);
		}

		videoGrabbers["active"] = activeGrabberNames;
	}
	videoGrabbers["available"] = getAvailableVideoGrabbers();

	// AUDIO
	QJsonObject audioGrabbers;
	if (GrabberWrapper::getInstance() != nullptr)
	{
		const QStringList activeGrabbers = GrabberWrapper::getInstance()->getActive(idx, GrabberTypeFilter::AUDIO);

		QJsonArray activeGrabberNames;
		for (const auto& grabberName : activeGrabbers)
		{
			activeGrabberNames.append(grabberName);
		}

		audioGrabbers["active"] = activeGrabberNames;
	}
	audioGrabbers["available"] = getAvailableAudioGrabbers() ;

	grabbers.insert("screen", screenGrabbers);
	grabbers.insert("video", videoGrabbers);
	grabbers.insert("audio", audioGrabbers);

	return grabbers;
}

QJsonObject JsonInfo::getCecInfo()
{
	QJsonObject cecInfo;
#if defined(ENABLE_CEC)
	cecInfo["enabled"] = true;
#else
	cecInfo["enabled"] = false;
#endif
	return cecInfo;
}

QJsonArray JsonInfo::getServices()
{
	// get available services
	QJsonArray services;

#if defined(ENABLE_BOBLIGHT_SERVER)
	services.append("boblight");
#endif

#if defined(ENABLE_CEC)
	services.append("cec");
#endif

#if defined(ENABLE_EFFECTENGINE)
	services.append("effectengine");
#endif

#if defined(ENABLE_FORWARDER)
	services.append("forwarder");
#endif

#if defined(ENABLE_FLATBUF_SERVER)
	services.append("flatbuffer");
#endif

#if defined(ENABLE_PROTOBUF_SERVER)
	services.append("protobuffer");
#endif

#if defined(ENABLE_MDNS)
	services.append("mDNS");
#endif
	services.append("SSDP");

	if (!getAvailableScreenGrabbers().isEmpty() || !getAvailableVideoGrabbers().isEmpty() || services.contains("flatbuffer") || services.contains("protobuffer"))
	{
		services.append("borderdetection");
	}
	return services;
}

QJsonArray JsonInfo::getComponents(const QSharedPointer<Hyperion>& hyperionInstance)
{
	// get available components
	QJsonArray component;
	std::map<hyperion::Components, bool> components;

	if (!hyperionInstance.isNull())
	{
		components = hyperionInstance->getComponentRegister()->getRegister();
	}
	else
	{
		ComponentRegister componentRegister(nullptr);
		components = componentRegister.getRegister();
	}

	for (const auto& comp : components)
	{
		QJsonObject item;
		item["name"] = QString::fromStdString(hyperion::componentToIdString(comp.first));
		item["enabled"] = comp.second;

		component.append(item);
	}
	return component;
}

QJsonArray JsonInfo::getInstanceInfo()
{
	QJsonArray instanceInfo;
	if (auto mgr = HyperionIManager::getInstanceWeak().toStrongRef())
	{
		for (const auto &entry : mgr->getInstanceData())
		{
			QJsonObject obj;
			obj.insert("friendly_name", entry["friendly_name"].toString());
			obj.insert("instance", entry["instance"].toInt());
			obj.insert("running", entry["running"].toBool());
			instanceInfo.append(obj);
		}
	}
	return instanceInfo;
}

QJsonArray JsonInfo::getTransformationInfo(const QSharedPointer<Hyperion>& hyperionInstance)
{
	// TRANSFORM INFORMATION (DEFAULT VALUES)
	QJsonArray transformArray;

	if (hyperionInstance.isNull())
	{
		return transformArray;
	}

	for (const QString &transformId : hyperionInstance->getAdjustmentIds())
	{
		QJsonObject transform;
		QJsonArray blacklevel;
		QJsonArray whitelevel;
		QJsonArray gamma;
		QJsonArray threshold;

		transform["id"] = transformId;
		transform["saturationGain"] = 1.0;
		transform["brightnessGain"] = 1.0;
		transform["saturationLGain"] = 1.0;
		transform["luminanceGain"] = 1.0;
		transform["luminanceMinimum"] = 0.0;

		for (int i = 0; i < 3; i++)
		{
			blacklevel.append(0.0);
			whitelevel.append(1.0);
			gamma.append(2.50);
			threshold.append(0.0);
		}

		transform.insert("blacklevel", blacklevel);
		transform.insert("whitelevel", whitelevel);
		transform.insert("gamma", gamma);
		transform.insert("threshold", threshold);

		transformArray.append(transform);
	}
	return transformArray;
}

QJsonArray JsonInfo::getActiveEffects(const QSharedPointer<Hyperion>& hyperionInstance)
{
	// ACTIVE EFFECT INFO
	QJsonArray activeEffects;

	if (hyperionInstance.isNull())
	{
		return activeEffects;
	}

#if defined(ENABLE_EFFECTENGINE)
	for (const ActiveEffectDefinition &activeEffectDefinition : hyperionInstance->getActiveEffects())
	{
		if (activeEffectDefinition.priority != PriorityMuxer::LOWEST_PRIORITY - 1)
		{
			QJsonObject activeEffect;
			activeEffect["script"] = activeEffectDefinition.script;
			activeEffect["name"] = activeEffectDefinition.name;
			activeEffect["priority"] = activeEffectDefinition.priority;
			activeEffect["timeout"] = activeEffectDefinition.timeout;
			activeEffect["args"] = activeEffectDefinition.args;
			activeEffects.append(activeEffect);
		}
	}
#endif
	return activeEffects;
}

QJsonArray JsonInfo::getActiveColors(const QSharedPointer<Hyperion>& hyperionInstance)
{
	// ACTIVE STATIC LED COLOR
	QJsonArray activeLedColors;

	QSharedPointer<Hyperion> hyperion = hyperionInstance;
	if (hyperion.isNull())
	{
		return activeLedColors;
	}

	const Hyperion::InputInfo &priorityInfo = hyperion->getPriorityInfo(hyperion->getCurrentPriority());
	if (priorityInfo.componentId == hyperion::COMP_COLOR && !priorityInfo.ledColors.empty())
	{
		// check if LED Color not Black (0,0,0)
		if ((priorityInfo.ledColors.begin()->red +
			 priorityInfo.ledColors.begin()->green +
			 priorityInfo.ledColors.begin()->blue !=
			 0))
		{
			QJsonObject LEDcolor;

			// add RGB Value to Array
			QJsonArray RGBValue;
			RGBValue.append(priorityInfo.ledColors.begin()->red);
			RGBValue.append(priorityInfo.ledColors.begin()->green);
			RGBValue.append(priorityInfo.ledColors.begin()->blue);
			LEDcolor.insert("RGB Value", RGBValue);

			uint16_t Hue;
			float Saturation;
			float Luminace;

			// add HSL Value to Array
			QJsonArray HSLValue;
			ColorSys::rgb2hsl(priorityInfo.ledColors.begin()->red,
							  priorityInfo.ledColors.begin()->green,
							  priorityInfo.ledColors.begin()->blue,
							  Hue, Saturation, Luminace);

			HSLValue.append(static_cast<double>(Hue));
			HSLValue.append(static_cast<double>(Saturation));
			HSLValue.append(static_cast<double>(Luminace));
			LEDcolor.insert("HSL Value", HSLValue);

			activeLedColors.append(LEDcolor);
		}
	}
	return activeLedColors;
}

QJsonObject JsonInfo::getSystemInfo()
{
	QJsonObject info;

	SysInfo::HyperionSysInfo data = SysInfo::get();
	QJsonObject systemInfo;
	systemInfo["kernelType"] = data.kernelType;
	systemInfo["kernelVersion"] = data.kernelVersion;
	systemInfo["architecture"] = data.architecture;
	systemInfo["cpuModelName"] = data.cpuModelName;
	systemInfo["cpuModelType"] = data.cpuModelType;
	systemInfo["cpuHardware"] = data.cpuHardware;
	systemInfo["cpuRevision"] = data.cpuRevision;
	systemInfo["wordSize"] = data.wordSize;
	systemInfo["productType"] = data.productType;
	systemInfo["productVersion"] = data.productVersion;
	systemInfo["prettyName"] = data.prettyName;
	systemInfo["hostName"] = data.hostName;
	systemInfo["domainName"] = data.domainName;
	systemInfo["isUserAdmin"] = data.isUserAdmin;
	systemInfo["qtVersion"] = data.qtVersion;
#if defined(ENABLE_EFFECTENGINE)
	systemInfo["pyVersion"] = data.pyVersion;
#endif
	info["system"] = systemInfo;

	QJsonObject hyperionInfo;
	hyperionInfo["version"] = QString(HYPERION_VERSION);
	hyperionInfo["build"] = QString(HYPERION_BUILD_ID);
#ifdef NDEBUG
	hyperionInfo["buildType"] = "Release";
#else
	hyperionInfo["buildType"] = "Debug";
#endif
	hyperionInfo["gitremote"] = QString(HYPERION_GIT_REMOTE);
	hyperionInfo["time"] = QString(BUILD_TIMESTAMP);
	QString hyperionId;
	if (auto auth = AuthManager::getInstanceWeak().toStrongRef())
	{
		hyperionId = auth->getID();
	}
	hyperionInfo["id"] = hyperionId;
	hyperionInfo["configDatabaseFile"] = DBManager::getFileInfo().absoluteFilePath();
	hyperionInfo["readOnlyMode"] = DBManager::isReadOnly();

	QCoreApplication* app = QCoreApplication::instance();
	hyperionInfo["isGuiMode"] = qobject_cast<QApplication*>(app) != nullptr;
	hyperionInfo["suspendEventsAvailable"] = OsEventHandler::getInstance()->isSuspendHandlerSupported();
	hyperionInfo["lockEventsAvailable"] = OsEventHandler::getInstance()->isLockHandlerSupported();

	info["hyperion"] = hyperionInfo;

	return info;
}

QJsonObject JsonInfo::discoverSources(const QString& sourceType, const QJsonObject& params)
{
	QJsonObject inputSourcesDiscovered;
	inputSourcesDiscovered.insert("sourceType", sourceType);

	if (sourceType == "video") {
		QJsonArray videoInputs = discoverVideoInputs(params);
		inputSourcesDiscovered["video_sources"] = videoInputs;
	} else if (sourceType == "audio") {
		QJsonArray audioInputs = discoverAudioInputs(params);
		inputSourcesDiscovered["audio_sources"] = audioInputs;
	} else if (sourceType == "screen") {
		QJsonArray screenInputs = discoverScreenInputs(params);
		inputSourcesDiscovered["video_sources"] = screenInputs;
	}

	return inputSourcesDiscovered;
}

template<typename GrabberType>
void JsonInfo::discoverGrabber(QJsonArray& inputs, const QJsonObject& params) const
{
	GrabberType grabber{};
	QJsonValue discoveryResult = grabber.discover(params);

	if (discoveryResult.isArray())
	{
		inputs = discoveryResult.toArray();
	}
	else
	{
		if (!discoveryResult.toObject().isEmpty())
		{
			inputs.append(discoveryResult);
		}
	}
}

QJsonArray JsonInfo::discoverVideoInputs(const QJsonObject& params) const
{
	QJsonArray videoInputs;

#ifdef ENABLE_V4L2
	discoverGrabber<V4L2Grabber>(videoInputs, params);
#endif

#ifdef ENABLE_MF
	discoverGrabber<MFGrabber>(videoInputs, params);
#endif

	return videoInputs;
}

QJsonArray JsonInfo::discoverAudioInputs(const QJsonObject& params) const
{
	QJsonArray audioInputs;

#ifdef ENABLE_AUDIO
#ifdef _WIN32
	discoverGrabber<AudioGrabberWindows>(audioInputs, params);
#endif

#ifdef __linux__
	discoverGrabber<AudioGrabberLinux>(audioInputs, params);
#endif

#endif

	return audioInputs;
}

QJsonArray JsonInfo::discoverScreenInputs(const QJsonObject& params) const
{
	QJsonArray screenInputs;

#ifdef ENABLE_DDA
	discoverGrabber<DDAGrabber>(screenInputs, params);
#endif

#if defined(ENABLE_DRM) && !defined(ENABLE_AMLOGIC)
	discoverGrabber<DRMFrameGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_OSX
	discoverGrabber<OsxFrameGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_QT
	discoverGrabber<QtGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_X11
	discoverGrabber<X11Grabber>(screenInputs, params);
#endif

#ifdef ENABLE_XCB
	discoverGrabber<XcbGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_WAYLAND
	discoverGrabber<WaylandGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_GAMESCOPE
	discoverGrabber<GamescopeGrabber>(screenInputs, params);
#endif

#if defined(ENABLE_FB) && !defined(ENABLE_AMLOGIC)
	discoverGrabber<FramebufferFrameGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_DISPMANX
	discoverGrabber<DispmanxFrameGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_AMLOGIC
	discoverGrabber<AmlogicGrabber>(screenInputs, params);
#endif

#ifdef ENABLE_DX
	discoverGrabber<DirectXGrabber>(screenInputs, params);
#endif

	return screenInputs;
}

QJsonObject JsonInfo::getConfiguration(const QList<quint8>& instanceIdsfilter, const QStringList& instanceFilteredTypes, const QStringList& globalFilterTypes )
{
	DBConfigManager configManager;
	return configManager.getConfiguration(instanceIdsfilter, instanceFilteredTypes, globalFilterTypes );
}
