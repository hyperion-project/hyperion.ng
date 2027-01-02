// Local-Hyperion includes
#include "LedDeviceNanoleaf.h"

//std includes
#include <sstream>
#include <iomanip>
#include <cmath>

// Qt includes
#include <QNetworkReply>
#include <QtEndian>

#include <ssdp/SSDPDiscover.h>
#include <utils/QStringUtils.h>

// mDNS net utils
#include <mdns/MdnsNetUtils.h>

// Constants
namespace {
	// Configuration settings
	const char CONFIG_HOST[] = "host";
	const char CONFIG_AUTH_TOKEN[] = "token";
	const char CONFIG_RESTORE_STATE[] = "restoreOriginalState";
	const char CONFIG_BRIGHTNESS[] = "brightness";
	const char CONFIG_BRIGHTNESS_OVERWRITE[] = "overwriteBrightness";

	const char CONFIG_PANEL_ORDER_TOP_DOWN[] = "panelOrderTopDown";
	const char CONFIG_PANEL_ORDER_LEFT_RIGHT[] = "panelOrderLeftRight";

	const bool DEFAULT_IS_RESTORE_STATE = true;
	const bool DEFAULT_IS_BRIGHTNESS_OVERWRITE = true;
	const int BRI_MAX = 100;

	// Panel configuration settings
	const char PANEL_GLOBALORIENTATION[] = "globalOrientation";
	const char PANEL_GLOBALORIENTATION_VALUE[] = "value";
	const char PANEL_LAYOUT[] = "layout";
	const char PANEL_NUM[] = "numPanels";
	const char PANEL_ID[] = "panelId";
	const char PANEL_POSITIONDATA[] = "positionData";
	const char PANEL_SHAPE_TYPE[] = "shapeType";
	const char PANEL_POS_X[] = "x";
	const char PANEL_POS_Y[] = "y";

	// List of State Information
	const char STATE_ON[] = "on";
	const char STATE_BRI[] = "brightness";
	const char STATE_HUE[] = "hue";
	const char STATE_SAT[] = "sat";
	const char STATE_CT[] = "ct";
	const char STATE_COLORMODE[] = "colorMode";
	const QStringList COLOR_MODES{ "hs", "ct", "effect" };
	const char STATE_VALUE[] = "value";

	// Device Data elements
	const char DEV_DATA_NAME[] = "name";
	const char DEV_DATA_MODEL[] = "model";
	const char DEV_DATA_MANUFACTURER[] = "manufacturer";
	const char DEV_DATA_FIRMWAREVERSION[] = "firmwareVersion";

	// Nanoleaf Stream Control elements
	const quint16 STREAM_CONTROL_DEFAULT_PORT = 60222;

	// Nanoleaf OpenAPI URLs
	const int API_DEFAULT_PORT = 16021;
	const char API_BASE_PATH[] = "/api/v1/%1/";
	const char API_ROOT[] = "";
	const char API_EXT_MODE_STRING_V2[] = "{\"write\" : {\"command\" : \"display\", \"animType\" : \"extControl\", \"extControlVersion\" : \"v2\"}}";
	const char API_STATE[] = "state";
	const char API_PANELLAYOUT[] = "panelLayout";
	const char API_EFFECT[] = "effects";
	const char API_IDENTIFY[] = "identify";
	const char API_ADD_USER[] = "new";
	const char API_EFFECT_SELECT[] = "select";

	//Nanoleaf Control data stream
	const int STREAM_FRAME_PANEL_NUM_SIZE = 2;
	const int STREAM_FRAME_PANEL_INFO_SIZE = 8;

	// Nanoleaf ssdp services
	const char SSDP_ID[] = "ssdp:all";
	const char SSDP_FILTER_HEADER[] = "ST";
	const char SSDP_NANOLEAF[] = "nanoleaf:nl*";
	const char SSDP_LIGHTPANELS[] = "nanoleaf_aurora:light";

	const double ROTATION_STEPS_DEGREE = 15.0;

} //End of constants


LedDeviceNanoleaf::LedDeviceNanoleaf(const QJsonObject& deviceConfig)
	: ProviderUdp(deviceConfig)
	, _restApi(nullptr)
	, _apiPort(API_DEFAULT_PORT)
	, _topDown(true)
	, _leftRight(true)
	, _extControlVersion(EXTCONTROLVERSIONS::V2)
	, _panelLedCount(0)
{
	NetUtils::discoverMdnsServices(_activeDeviceType);
}

LedDevice* LedDeviceNanoleaf::construct(const QJsonObject& deviceConfig)
{
	return new LedDeviceNanoleaf(deviceConfig);
}

bool LedDeviceNanoleaf::init(const QJsonObject& deviceConfig)
{
	// Overwrite non supported/required features
	setLatchTime(0);
	setRewriteTime(0);

	if (deviceConfig["rewriteTime"].toInt(0) > 0)
	{
		Info(_log, "Device Nanoleaf does not require rewrites. Refresh time is ignored.");
	}
	qCDebug(leddevice_config).noquote() << "deviceConfig:" << JsonUtils::toCompact(_devConfig);

	if (!ProviderUdp::init(deviceConfig))
	{
		return false;
	}

	//Set hostname as per configuration and default port
	_hostName = deviceConfig[CONFIG_HOST].toString();
	_port = STREAM_CONTROL_DEFAULT_PORT;
	_apiPort = API_DEFAULT_PORT;
	_authToken = deviceConfig[CONFIG_AUTH_TOKEN].toString();

	_isRestoreOrigState = _devConfig[CONFIG_RESTORE_STATE].toBool(DEFAULT_IS_RESTORE_STATE);
	_isBrightnessOverwrite = _devConfig[CONFIG_BRIGHTNESS_OVERWRITE].toBool(DEFAULT_IS_BRIGHTNESS_OVERWRITE);
	_brightness = _devConfig[CONFIG_BRIGHTNESS].toInt(BRI_MAX);

	Debug(_log, "Hostname/IP       : %s", QSTRING_CSTR(_hostName));
	Debug(_log, "RestoreOrigState  : %d", _isRestoreOrigState);
	Debug(_log, "Overwrite Brightn.: %d", _isBrightnessOverwrite);
	Debug(_log, "Set Brightness to : %d", _brightness);

	// Read panel organisation configuration
	_topDown = deviceConfig[CONFIG_PANEL_ORDER_TOP_DOWN].toString("top2down") == "top2down";
	_leftRight = deviceConfig[CONFIG_PANEL_ORDER_LEFT_RIGHT].toString("left2right") == "left2right";

	return true;
}

int LedDeviceNanoleaf::getHwLedCount(const QJsonObject& jsonLayout) const
{
	int hwLedCount{ 0 };

	const QJsonArray positionData = jsonLayout[PANEL_POSITIONDATA].toArray();
	for (const QJsonValue& value : positionData)
	{
		QJsonObject panelObj = value.toObject();
		int panelId = panelObj[PANEL_ID].toInt();
		int panelshapeType = panelObj[PANEL_SHAPE_TYPE].toInt();

		qCDebug(leddevice_properties) << "Panel [" << panelId << "] - Type: [" << panelshapeType << "]";
		if (hasLEDs(static_cast<SHAPETYPES>(panelshapeType)))
		{
			++hwLedCount;
		}
		else
		{
			qCDebug(leddevice_properties) << "Rhythm/Shape/Lines Controller panel skipped.";
		}
	}
	return hwLedCount;
}

bool LedDeviceNanoleaf::hasLEDs(const SHAPETYPES& panelshapeType) const
{
	bool hasLED {true};
	// Skip non LED panel types
	switch (panelshapeType)
	{
	case SHAPETYPES::SHAPES_CONTROLLER:
	case SHAPETYPES::LINES_CONECTOR:
	case SHAPETYPES::CONTROLLER_CAP:
	case SHAPETYPES::POWER_CONNECTOR:
	case SHAPETYPES::RHYTM:
		qCDebug(leddevice_properties) << "Rhythm/Shape/Lines Controller panel skipped.";
		hasLED = false;
		break;
	default:
		break;
	}

	return hasLED;
}

bool LedDeviceNanoleaf::initLedsConfiguration()
{
	//Get Nanoleaf device details and configuration

	// Read Panel count and panel Ids
	_restApi->setPath(API_ROOT);
	httpResponse response = _restApi->get();
	if (response.error())
	{
		QString errorReason = QString("Getting device details failed with error: '%1'").arg(response.getErrorReason());
		this->setInError(errorReason);
		return false;
	}

	QJsonObject jsonAllPanelInfo = response.getBody().object();

	QString deviceName = jsonAllPanelInfo[DEV_DATA_NAME].toString();
	_deviceModel = jsonAllPanelInfo[DEV_DATA_MODEL].toString();
	QString deviceManufacturer = jsonAllPanelInfo[DEV_DATA_MANUFACTURER].toString();
	_deviceFirmwareVersion = jsonAllPanelInfo[DEV_DATA_FIRMWAREVERSION].toString();

	Debug(_log, "Name           : %s", QSTRING_CSTR(deviceName));
	Debug(_log, "Model          : %s", QSTRING_CSTR(_deviceModel));
	Debug(_log, "Manufacturer   : %s", QSTRING_CSTR(deviceManufacturer));
	Debug(_log, "FirmwareVersion: %s", QSTRING_CSTR(_deviceFirmwareVersion));

	// Get panel details from /panelLayout/layout
	QJsonObject jsonPanelLayout = jsonAllPanelInfo[API_PANELLAYOUT].toObject();

	const QJsonObject globalOrientation = jsonPanelLayout[PANEL_GLOBALORIENTATION].toObject();
	int orientation = globalOrientation[PANEL_GLOBALORIENTATION_VALUE].toInt();

	int degreesToRotate {orientation};
	bool isRotated {false};
	if (degreesToRotate > 0)
	{
		isRotated = true;
		auto degreeRounded = static_cast<int>(round(degreesToRotate / ROTATION_STEPS_DEGREE) * ROTATION_STEPS_DEGREE);
		degreesToRotate = (degreeRounded +360) % 360;
	}

	//Nanoleaf orientation is counter-clockwise
	degreesToRotate *= -1;

	double radians = (degreesToRotate * std::acos(-1)) / 180;
	qCDebug(leddevice_config) << "globalOrientation:" << orientation << ", degreesToRotate:" << degreesToRotate << ", radians:" << radians;

	QJsonObject jsonLayout = jsonPanelLayout[PANEL_LAYOUT].toObject();

	_panelLedCount = getHwLedCount(jsonLayout);
	_devConfig["hardwareLedCount"] = _panelLedCount;

	int panelNum = jsonLayout[PANEL_NUM].toInt();
	const QJsonArray positionData = jsonLayout[PANEL_POSITIONDATA].toArray();

	std::map<int, std::map<int, std::vector<int>>> panelMap;

	// Loop over all children.
	for (const QJsonValue& value : positionData)
	{
		QJsonObject panelObj = value.toObject();

		int panelId = panelObj[PANEL_ID].toInt();
		int panelshapeType = panelObj[PANEL_SHAPE_TYPE].toInt();
		int posX = panelObj[PANEL_POS_X].toInt();
		int posY = panelObj[PANEL_POS_Y].toInt();

		int panelX;
		int panelY;
		if (isRotated)
		{
			panelX = static_cast<int>(round(posX * cos(radians) - posY * sin(radians)));
			panelY = static_cast<int>(round(posX * sin(radians) + posY * cos(radians)));
		}
		else
		{
			panelX = posX;
			panelY = posY;
		}

		if (hasLEDs(static_cast<SHAPETYPES>(panelshapeType)))
		{
			panelMap[panelY][panelX];
			panelMap[panelY][panelX].push_back(panelId);
			if (panelMap[panelY][panelX].size() > 1) {
				qCDebug(leddevice_config) << QString("Use  Panel [%1] (%2,%3) - Type: [%4] (Overlapping %5 other Panels)").arg(panelId).arg(panelX).arg(panelY).arg(panelshapeType).arg(panelMap[panelY][panelX].size() - 1);
			} else {
				qCDebug(leddevice_config) << QString("Use  Panel [%1] (%2,%3) - Type: [%4]").arg(panelId).arg(panelX).arg(panelY).arg(panelshapeType);
			}
		}
		else
		{
			qCDebug(leddevice_config) << QString("Skip Panel [%1] (%2,%3) - Type: [%4]").arg(panelId).arg(panelX).arg(panelY).arg(panelshapeType);
		}
	}

	// Travers panels top down
	_panelIds.clear();
	for (auto posY = panelMap.crbegin(); posY != panelMap.crend(); ++posY)
	{
		// Sort panels left to right
		if (_leftRight)
		{
			for (auto posX = posY->second.cbegin(); posX != posY->second.cend(); ++posX)
			{
				for (auto ledId = posX->second.cbegin(); ledId != posX->second.cend(); ++ledId)
				{
					qCDebug(leddevice_config) << QString("panelMap[%1][%2]=%3").arg(posY->first).arg(posX->first).arg(*ledId);
					if (_topDown)
					{
						_panelIds.push_back(*ledId);
					}
					else
					{
						_panelIds.push_front(*ledId);
					}
				}
			}
		}
		else
		{
			// Sort panels right to left
			for (auto posX = posY->second.crbegin(); posX != posY->second.crend(); ++posX)
			{
				for (auto ledId = posX->second.cbegin(); ledId != posX->second.cend(); ++ledId)
				{
					qCDebug(leddevice_config) << QString("panelMap[%1][%2]=%3").arg(posY->first).arg(posX->first).arg(*ledId);
					if (_topDown)
					{
						_panelIds.push_back(*ledId);
					}
					else
					{
						_panelIds.push_front(*ledId);
					}
				}
			}
		}
	}

	Debug(_log, "PanelsNum      : %d", panelNum);
	Debug(_log, "PanelLedCount  : %d", _panelLedCount);
	Debug(_log, "Sort Top>Down  : %d", _topDown);
	Debug(_log, "Sort Left>Right: %d", _leftRight);

	qCDebug(leddevice_config) << "PanelMap size  :" << panelMap.size();
	qCDebug(leddevice_config) << "PanelIds count :" << _panelIds.size();

	// Check. if enough panels were found.
	int configuredLedCount = this->getLedCount();
	if (_panelLedCount < configuredLedCount)
	{
		QString errorReason = QString("Not enough panels [%1] for configured LEDs [%2] found!")
			.arg(_panelLedCount)
			.arg(configuredLedCount);
		this->setInError(errorReason, false);
		return false;
	}

	if (_panelLedCount > this->getLedCount())
	{
		Info(_log, "%s: More panels [%d] than configured LEDs [%d].", QSTRING_CSTR(this->getActiveDeviceType()), _panelLedCount, configuredLedCount);
	}

	//Check that panel count matches working list created for processing
	if (_panelLedCount != _panelIds.size())
	{
		QString errorReason = QString("Number of available panels [%1] do not match panel-ID look-up list [%2]!")
			.arg(_panelLedCount)
			.arg(_panelIds.size());
		this->setInError(errorReason, false);
		return false;
	}

	return true;
}

bool LedDeviceNanoleaf::openRestAPI()
{
	if (_hostName.isNull())
	{
		Error(_log, "Empty hostname or IP address. REST API cannot be initiatised.");
		return false;
	}

	if ( _restApi.isNull() )
	{
		_restApi.reset(new ProviderRestApi(_hostName, _apiPort));
		_restApi->setLogger(_log);

		//Base-path is api-path + authentication token
		_restApi->setBasePath(QString(API_BASE_PATH).arg(_authToken));
	}

	return true;
}

int LedDeviceNanoleaf::open()
{
	_isDeviceReady = false;
	this->setIsRecoverable(true);

	NetUtils::convertMdnsToIp(_log, _hostName, _apiPort);
	if ( !openRestAPI() )
	{
		return -1;
	}

	// Read LedDevice configuration and validate against device configuration
	if (initLedsConfiguration() && ProviderUdp::open() == 0)
	{
		// Everything is OK, device is ready
		_isDeviceReady = true;
	}

	return _isDeviceReady ? 0 : -1;
}

QJsonArray LedDeviceNanoleaf::discover()
{
	QJsonArray deviceList;

	SSDPDiscover discover;

	// Search for Canvas and Light-Panels
	QString searchTargetFilter = QString("%1|%2").arg(SSDP_NANOLEAF, SSDP_LIGHTPANELS);

	discover.setSearchFilter(searchTargetFilter, SSDP_FILTER_HEADER);
	QString searchTarget = SSDP_ID;

	if (discover.discoverServices(searchTarget) > 0)
	{
		deviceList = discover.getServicesDiscoveredJson();
	}

	return deviceList;
}

QJsonObject LedDeviceNanoleaf::discover(const QJsonObject& /*params*/)
{
	QJsonObject devicesDiscovered;
	devicesDiscovered.insert("ledDeviceType", _activeDeviceType);

	QJsonArray deviceList;

#ifdef ENABLE_MDNS
	QString discoveryMethod("mDNS");
	deviceList = MdnsBrowser::getInstance().data()->getServicesDiscoveredJson(
		MdnsServiceRegister::getServiceType(_activeDeviceType),
		MdnsServiceRegister::getServiceNameFilter(_activeDeviceType),
		DEFAULT_DISCOVER_TIMEOUT
	);
#else
	QString discoveryMethod("ssdp");
	deviceList = discover();
#endif

	devicesDiscovered.insert("discoveryMethod", discoveryMethod);
	devicesDiscovered.insert("devices", deviceList);

	return devicesDiscovered;
}

void LedDeviceNanoleaf::discoverAsync(const QJsonObject& /*params*/, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	QPointer<LedDeviceNanoleaf> self(this);
	QString const activeDeviceType = _activeDeviceType;
#ifdef ENABLE_MDNS
	MdnsBrowser::getInstance()->discoverServicesAsync(
		MdnsServiceRegister::getServiceType(activeDeviceType),
		MdnsServiceRegister::getServiceNameFilter(activeDeviceType),
		DEFAULT_DISCOVER_TIMEOUT,
		context,
		[self, activeDeviceType, context, callback = std::move(callback)](QJsonArray deviceList) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			QJsonObject devicesDiscovered;
			devicesDiscovered.insert("ledDeviceType", activeDeviceType);
			devicesDiscovered.insert("discoveryMethod", QStringLiteral("mDNS"));
			devicesDiscovered.insert("devices", deviceList);
			callback(devicesDiscovered);
		});
#else
	auto ssdp = QSharedPointer<SSDPDiscover>::create();
	QString const searchTargetFilter = QString("%1|%2").arg(SSDP_NANOLEAF, SSDP_LIGHTPANELS);
	ssdp->setSearchFilter(searchTargetFilter, SSDP_FILTER_HEADER);
	ssdp->discoverServicesAsync(SSDP_ID, "LOCATION", context,
		[self, ssdp, activeDeviceType, context, callback = std::move(callback)](QJsonArray deviceList) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			QJsonObject devicesDiscovered;
			devicesDiscovered.insert("ledDeviceType", activeDeviceType);
			devicesDiscovered.insert("discoveryMethod", QStringLiteral("ssdp"));
			devicesDiscovered.insert("devices", deviceList);
			callback(devicesDiscovered);
		});
#endif
}

QJsonObject LedDeviceNanoleaf::getProperties(const QJsonObject& params)
{
	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;
	_authToken = params[CONFIG_AUTH_TOKEN].toString("");

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	NetUtils::convertMdnsToIp(_log, _hostName, _apiPort);
	if (!openRestAPI())
	{
		return {};
	}

	QJsonObject properties;

	QString filter = params["filter"].toString("");
	_restApi->setPath(filter);

	// Perform request
	httpResponse response = _restApi->get();
	if (response.error())
	{
		Warning(_log, "%s get properties failed with error: '%s'", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
	}
	QJsonObject propertiesDetails = response.getBody().object();
	if (!propertiesDetails.isEmpty())
	{
		QJsonObject jsonLayout = propertiesDetails.value(API_PANELLAYOUT).toObject().value(PANEL_LAYOUT).toObject();
		_panelLedCount = getHwLedCount(jsonLayout);
		propertiesDetails.insert("ledCount", getHwLedCount(jsonLayout));
	}
	properties.insert("properties", propertiesDetails);

	return properties;
}

void LedDeviceNanoleaf::getPropertiesAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;
	_authToken = params[CONFIG_AUTH_TOKEN].toString("");
	QString const filter = params["filter"].toString("");

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	QPointer<LedDeviceNanoleaf> self(this);
	NetUtils::convertMdnsToIpAsync(_log, _hostName, _apiPort, QAbstractSocket::AnyIPProtocol, context,
		[self, filter, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int resolvedPort) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			self->_hostName = resolvedHost;
			self->_apiPort = resolvedPort;
			if (!self->openRestAPI())
			{
				callback({});
				return;
			}

			self->_restApi->setPath(filter);
			self->_restApi->getAsync(context, [self, context, callback](const httpResponse& response) {
				if (self.isNull() || context.isNull())
				{
					return;
				}
				if (response.error())
				{
					Warning(self->_log, "%s get properties failed with error: '%s'", QSTRING_CSTR(self->_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
				}
				QJsonObject propertiesDetails = response.getBody().object();
				if (!propertiesDetails.isEmpty())
				{
					QJsonObject jsonLayout = propertiesDetails.value(API_PANELLAYOUT).toObject().value(PANEL_LAYOUT).toObject();
					self->_panelLedCount = self->getHwLedCount(jsonLayout);
					propertiesDetails.insert("ledCount", self->_panelLedCount);
				}
				QJsonObject properties;
				properties.insert("properties", propertiesDetails);
				callback(properties);
			});
		});
}

void LedDeviceNanoleaf::identify(const QJsonObject& params)
{
	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;
	_authToken = params[CONFIG_AUTH_TOKEN].toString("");

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	NetUtils::convertMdnsToIp(_log, _hostName, _apiPort);
	if ( !openRestAPI() )
	{
		return;
	}

	_restApi->setPath(API_IDENTIFY);
	httpResponse response = _restApi->put();
	if (response.error())
	{
		Warning(_log, "%s identification failed with error: '%s'", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
	}
}

void LedDeviceNanoleaf::identifyAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceVoidCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;
	_authToken = params[CONFIG_AUTH_TOKEN].toString("");

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	QPointer<LedDeviceNanoleaf> self(this);
	NetUtils::convertMdnsToIpAsync(_log, _hostName, _apiPort, QAbstractSocket::AnyIPProtocol, context,
		[self, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int resolvedPort) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			self->_hostName = resolvedHost;
			self->_apiPort = resolvedPort;
			if (!self->openRestAPI())
			{
				callback();
				return;
			}

			self->_restApi->setPath(API_IDENTIFY);
			self->_restApi->putAsync(QString(), context, [self, context, callback](const httpResponse& response) {
				if (self.isNull() || context.isNull())
				{
					return;
				}
				if (response.error())
				{
					Warning(self->_log, "%s identification failed with error: '%s'", QSTRING_CSTR(self->_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
				}
				callback();
			});
		});
}

QJsonObject LedDeviceNanoleaf::addAuthorization(const QJsonObject& params)
{
	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;

	Info(_log, "Generate user authorization token for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	NetUtils::convertMdnsToIp(_log, _hostName, _apiPort);
	if ( !openRestAPI() )
	{
		return {};
	}

	_restApi->setBasePath(QString(API_BASE_PATH).arg(API_ADD_USER));
	httpResponse response = _restApi->post();
	if (response.error())
	{
		Warning(_log, "%s generating user authorization token failed with error: '%s'", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
		return {};
	}

	Debug(_log, "Generated user authorization token: \"%s\"", QSTRING_CSTR(response.getBody().object().value("auth_token").toString()));
	return response.getBody().object();
}

void LedDeviceNanoleaf::addAuthorizationAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;

	Info(_log, "Generate user authorization token for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	QPointer<LedDeviceNanoleaf> self(this);
	NetUtils::convertMdnsToIpAsync(_log, _hostName, _apiPort, QAbstractSocket::AnyIPProtocol, context,
		[self, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int resolvedPort) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			self->_hostName = resolvedHost;
			self->_apiPort = resolvedPort;
			if (!self->openRestAPI())
			{
				callback({});
				return;
			}

			self->_restApi->setBasePath(QString(API_BASE_PATH).arg(API_ADD_USER));
			self->_restApi->postAsync(QString(), context, [self, context, callback](const httpResponse& response) {
				if (self.isNull() || context.isNull())
				{
					return;
				}
				if (response.error())
				{
					Warning(self->_log, "%s generating user authorization token failed with error: '%s'", QSTRING_CSTR(self->_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
					callback({});
					return;
				}
				Debug(self->_log, "Generated user authorization token: \"%s\"", QSTRING_CSTR(response.getBody().object().value("auth_token").toString()));
				callback(response.getBody().object());
			});
		});
}

bool LedDeviceNanoleaf::powerOn()
{
	if ( !_isDeviceReady)
	{
		return false;
	}

	if (!changeToExternalControlMode())
	{
		return false;
	}

	QJsonObject newState;

	QJsonObject onValue{ {STATE_VALUE, true} };
	newState.insert(STATE_ON, onValue);

	if (_isBrightnessOverwrite)
	{
		QJsonObject briValue{ {STATE_VALUE, _brightness} };
		newState.insert(STATE_BRI, briValue);
	}

	//Power-on Nanoleaf device
	_restApi->setPath(API_STATE);
	httpResponse response = _restApi->put(newState);
	if (response.error())
	{
		QString errorReason = QString("Power-on request failed with error: '%1'").arg(response.getErrorReason());
		this->setInError(errorReason);
		return false;
	}

	return true;
}

bool LedDeviceNanoleaf::powerOff()
{
	if (!_isDeviceReady)
	{
		return false;
	}

	QJsonObject newState;

	QJsonObject onValue{ {STATE_VALUE, false} };
	newState.insert(STATE_ON, onValue);

	//Power-off the Nanoleaf device physically
	_restApi->setPath(API_STATE);
	httpResponse response = _restApi->put(newState);
	if (response.error())
	{
		QString errorReason = QString("Power-off request failed with error: '%1'").arg(response.getErrorReason());
		this->setInError(errorReason);
		return false;
	}

	return true;
}

bool LedDeviceNanoleaf::storeState()
{
	if (!_isRestoreOrigState)
	{
		return true;
	}

	if (!_isDeviceReady)
	{
		return false;
	}

	_restApi->setPath(API_STATE);

	httpResponse response = _restApi->get();
	if (response.error())
	{
		QString errorReason = QString("Storing device state failed with error: '%1'").arg(response.getErrorReason());
		setInError(errorReason);
		return false;
	}

	_originalStateProperties = response.getBody().object();
	qCDebug(leddevice_properties).noquote() << "Original State Properties:" << JsonUtils::toCompact(_originalStateProperties);

	QJsonObject isOn = _originalStateProperties.value(STATE_ON).toObject();
	if (!isOn.isEmpty())
	{
		_originalIsOn = isOn[STATE_VALUE].toBool();
	}

	QJsonObject bri = _originalStateProperties.value(STATE_BRI).toObject();
	if (!bri.isEmpty())
	{
		_originalBri = bri[STATE_VALUE].toInt();
	}

	_originalColorMode = _originalStateProperties[STATE_COLORMODE].toString();

	switch (COLOR_MODES.indexOf(_originalColorMode)) {
	case 0:
	{
		// hs
		QJsonObject hue = _originalStateProperties.value(STATE_HUE).toObject();
		if (!hue.isEmpty())
		{
			_originalHue = hue[STATE_VALUE].toInt();
		}
		QJsonObject sat = _originalStateProperties.value(STATE_SAT).toObject();
		if (!sat.isEmpty())
		{
			_originalSat = sat[STATE_VALUE].toInt();
		}
		break;
	}
	case 1:
	{
		// ct
		QJsonObject ct = _originalStateProperties.value(STATE_CT).toObject();
		if (!ct.isEmpty())
		{
			_originalCt = ct[STATE_VALUE].toInt();
		}
		break;
	}
	case 2:
	{
		// effect
		_restApi->setPath(API_EFFECT);

		httpResponse responseEffects = _restApi->get();
		if (responseEffects.error())
		{
			QString errorReason = QString("Storing device state failed with error: '%1'").arg(responseEffects.getErrorReason());
			setInError(errorReason);
			return false;
		}
		else
		{
			QJsonObject effects = responseEffects.getBody().object();
			qCDebug(leddevice_properties).noquote() << "effects:" << JsonUtils::toCompact(effects);
			_originalEffect = effects[API_EFFECT_SELECT].toString();
			_originalIsDynEffect = _originalEffect != "*Dynamic*" || _originalEffect == "*Solid*" || _originalEffect == "*ExtControl*";
		}
		break;
	}
	default:
		QString errorReason = QString("Unknown ColorMode: '%1'").arg(_originalColorMode);
		setInError(errorReason);
		return false;
		break;
	}

	return true;
}

bool LedDeviceNanoleaf::restoreState()
{
	if (!_isRestoreOrigState)
	{
		return true;
	}

	QJsonObject newState;
	switch (COLOR_MODES.indexOf(_originalColorMode)) {
	case 0:
	{	// hs
		QJsonObject hueValue{ {STATE_VALUE, _originalHue} };
		newState.insert(STATE_HUE, hueValue);
		QJsonObject satValue{ {STATE_VALUE, _originalSat} };
		newState.insert(STATE_SAT, satValue);
		break;
	}
	case 1:
	{	// ct
		QJsonObject ctValue{ {STATE_VALUE, _originalCt} };
		newState.insert(STATE_CT, ctValue);
		break;
	}
	case 2:
	{	// effect
		if (!_originalIsDynEffect)
		{
			QJsonObject newEffect;
			newEffect[API_EFFECT_SELECT] = _originalEffect;
			_restApi->setPath(API_EFFECT);
			httpResponse response = _restApi->put(newEffect);
			if (response.error())
			{
				Warning(_log, "%s restoring effect failed with error: '%s'", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
			}
		}
		else {
			Info(_log, "%s cannot restore dynamic or solid effects. Device is switched off instead", QSTRING_CSTR(_activeDeviceType));
			_originalIsOn = false;
		}
		break;
	}
	default:
		Warning(_log, "%s restoring failed with error: Unknown ColorMode", QSTRING_CSTR(_activeDeviceType));
		return false;
	}

	if (!_originalIsDynEffect)
	{
		QJsonObject briValue{ {STATE_VALUE, _originalBri} };
		newState.insert(STATE_BRI, briValue);
	}

	QJsonObject onValue{ {STATE_VALUE, _originalIsOn} };
	newState.insert(STATE_ON, onValue);

	_restApi->setPath(API_STATE);

	httpResponse response = _restApi->put(newState);

	if (response.error())
	{
		Warning(_log, "%s restoring state failed with error: '%s'", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
		return false;
	}

	return true;
}

bool LedDeviceNanoleaf::changeToExternalControlMode()
{
	QJsonDocument resp;
	return changeToExternalControlMode(resp);
}

bool LedDeviceNanoleaf::changeToExternalControlMode(QJsonDocument& resp)
{
	Debug(_log, "Set Nanoleaf to External Control (UDP) streaming mode");

	//Enable UDP Mode v2
	_extControlVersion = EXTCONTROLVERSIONS::V2;

	_restApi->setPath(API_EFFECT);
	httpResponse response = _restApi->put(API_EXT_MODE_STRING_V2);
	if (response.error())
	{
		QString errorReason = QString("Change to external control mode failed with error: '%1'").arg(response.getErrorReason());
		this->setInError(errorReason);
		return false;
	}

	resp = response.getBody();
	return true;
}

int LedDeviceNanoleaf::write(const QVector<ColorRgb>& ledValues)
{
	int retVal = 0;

	//
	//    nPanels         2B
	//    panelID         2B
	//    <R> <G> <B>     3B
	//    <W>             1B
	//    tranitionTime   2B
	//
	// Note: Nanoleaf Light Panels (Aurora) now support External Control V2 (tested with FW 3.2.0)

	int udpBufferSize = STREAM_FRAME_PANEL_NUM_SIZE + _panelLedCount * STREAM_FRAME_PANEL_INFO_SIZE;

	QByteArray udpbuffer;
	udpbuffer.resize(udpBufferSize);

	int i = 0;

	// Set number of panels
	qToBigEndian<quint16>(static_cast<quint16>(_panelLedCount), udpbuffer.data() + i);
	i += 2;

	ColorRgb color;

	for (int panelCounter = 0; panelCounter < _panelLedCount; ++panelCounter)
	{
		// Set panelID
		int panelID = _panelIds[panelCounter];
		qToBigEndian<quint16>(static_cast<quint16>(panelID), udpbuffer.data() + i);
		i += 2;

		// Set panel's color LEDs
		if (panelCounter < this->getLedCount()) {
			color = ledValues.at(panelCounter);
		}
		else
		{
			// Set panels not configured to black
			color = ColorRgb::BLACK;
			qCDebug(leddevice_write) << QString("[%1] >= panelLedCount [%2] => Set to BLACK").arg(panelCounter).arg(_panelLedCount);
		}

		udpbuffer[i] = static_cast<char>(color.red);
		++i;
		udpbuffer[i] = static_cast<char>(color.green);
		++i;
		udpbuffer[i] = static_cast<char>(color.blue);
		++i;

		// Set white LED
		udpbuffer[i] = 0; // W not set manually
		++i;

		// Set transition time
		unsigned char tranitionTime = 1; // currently fixed at value 1 which corresponds to 100ms
		qToBigEndian<quint16>(static_cast<quint16>(tranitionTime), udpbuffer.data() + i);
		i += 2;

		qCDebug(leddevice_write) << QString("[%1] Color: {%2,%3,%4}").arg(panelCounter).arg(color.red).arg(color.green).arg(color.blue);
	}

	qCDebug(leddevice_write) << QString("UDP-Address [%1], UDP-Port [%2], udpBufferSize[%3], Bytes to send [%4]").arg(_hostName).arg(_port).arg(udpBufferSize).arg(i);
	qCDebug(leddevice_write) << QString("packet: [%1]").arg(toHex(udpbuffer, 64));

	retVal = writeBytes(udpbuffer);
	return retVal;
}
