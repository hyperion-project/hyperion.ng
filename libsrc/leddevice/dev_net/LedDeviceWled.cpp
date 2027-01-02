// Local-Hyperion includes
#include "LedDeviceWled.h"

#include <chrono>

#include <utils/QStringUtils.h>
#include <utils/WaitTime.h>
#include <utils/version.hpp>

// mDNS net utils
#include <mdns/MdnsNetUtils.h>

// Constants
namespace {
// Configuration settings
const char CONFIG_HOST[] = "host";
const char CONFIG_STREAM_PROTOCOL[] = "streamProtocol";
const char CONFIG_RESTORE_STATE[] = "restoreOriginalState";
const char CONFIG_STAY_ON_AFTER_STREAMING[] = "stayOnAfterStreaming";

const char CONFIG_BRIGHTNESS[] = "brightness";
const char CONFIG_BRIGHTNESS_OVERWRITE[] = "overwriteBrightness";
const char CONFIG_SYNC_OVERWRITE[] = "overwriteSync";

const char CONFIG_STREAM_SEGMENTS[] = "segments";
const char CONFIG_STREAM_SEGMENT_ID[] = "streamSegmentId";
const char CONFIG_SWITCH_OFF_OTHER_SEGMENTS[] = "switchOffOtherSegments";

const char DEFAULT_STREAM_PROTOCOL[] = "DDP";

// UDP-RAW
const int UDP_STREAM_DEFAULT_PORT = 19446;

// Version constraints
const char WLED_VERSION_DDP[] = "0.11.0";
const char WLED_VERSION_SEGMENT_STREAMING[] = "0.13.3";

// WLED JSON-API elements
const int API_DEFAULT_PORT = -1; //Use default port per communication scheme

const char API_BASE_PATH[] = "/json/";
const char API_PATH_STATE[] = "state";
const char API_PATH_INFO[] = "info";

// List of State keys
const char STATE_ON[] = "on";
const char STATE_BRI[] = "bri";
const char STATE_LIVE[] = "live";
const char STATE_LOR[] = "lor";
const char STATE_SEG[] = "seg";
const char STATE_SEG_ID[] = "id";
const char STATE_SEG_LEN[] = "len";
const char STATE_SEG_FX[] = "fx";
const char STATE_SEG_SX[] = "sx";
const char STATE_MAINSEG[] = "mainseg";
const char STATE_UDPN[] = "udpn";
const char STATE_UDPN_SEND[] = "send";
const char STATE_UDPN_RECV[] = "recv";
const char STATE_TRANSITIONTIME_CURRENTCALL[] = "tt";

// List of Info keys
const char INFO_VER[] = "ver";
const char INFO_LIVESEG[] = "liveseg";

//Default state values
const bool DEFAULT_IS_RESTORE_STATE = false;
const bool DEFAULT_IS_STAY_ON_AFTER_STREAMING = false;
const bool DEFAULT_IS_BRIGHTNESS_OVERWRITE = true;
const int BRI_MAX = 255;
const bool DEFAULT_IS_SYNC_OVERWRITE = true;
const int DEFAULT_SEGMENT_ID = -1;
const bool DEFAULT_IS_SWITCH_OFF_OTHER_SEGMENTS = true;

constexpr std::chrono::milliseconds DEFAULT_IDENTIFY_TIME{ 2000 };

} //End of constants

LedDeviceWled::LedDeviceWled(const QJsonObject &deviceConfig)
	: ProviderUdp(deviceConfig), LedDeviceUdpDdp(deviceConfig), LedDeviceUdpRaw(deviceConfig)
	  ,_restApi(nullptr)
	  ,_apiPort(API_DEFAULT_PORT)
	  ,_currentVersion("")
	  ,_isBrightnessOverwrite(DEFAULT_IS_BRIGHTNESS_OVERWRITE)
	  ,_brightness (BRI_MAX)
	  ,_isSyncOverwrite(DEFAULT_IS_SYNC_OVERWRITE)
	  ,_originalStateUdpnSend(false)
	  ,_originalStateUdpnRecv(true)
	  ,_isStreamDDP(true)
	  ,_streamSegmentId(DEFAULT_SEGMENT_ID)
	  ,_isSwitchOffOtherSegments(DEFAULT_IS_SWITCH_OFF_OTHER_SEGMENTS)
	  ,_isStreamToSegment(false)
{
	TRACK_SCOPE_SUBCOMPONENT();
	NetUtils::discoverMdnsServices(_activeDeviceType);
}

LedDeviceWled::~LedDeviceWled()
{
	TRACK_SCOPE_SUBCOMPONENT();
}

LedDevice* LedDeviceWled::construct(const QJsonObject &deviceConfig)
{
	return new LedDeviceWled(deviceConfig);
}

bool LedDeviceWled::init(const QJsonObject &deviceConfig)
{
	bool isInitOK {false};

	QString streamProtocol = _devConfig[CONFIG_STREAM_PROTOCOL].toString(DEFAULT_STREAM_PROTOCOL);

	if (streamProtocol != DEFAULT_STREAM_PROTOCOL)
	{
		_isStreamDDP = false;
	}
	Debug(_log, "Stream protocol   : %s", QSTRING_CSTR(streamProtocol));
	Debug(_log, "Stream DDP        : %d", _isStreamDDP);

	if (_isStreamDDP)
	{
		LedDeviceUdpDdp::init(deviceConfig);
	}
	else
	{
		_devConfig["port"] = UDP_STREAM_DEFAULT_PORT;
		LedDeviceUdpRaw::init(_devConfig);
	}

	if (!_isDeviceInError)
	{
		_apiPort = API_DEFAULT_PORT;
		_isRestoreOrigState = _devConfig[CONFIG_RESTORE_STATE].toBool(DEFAULT_IS_RESTORE_STATE);
		_isStayOnAfterStreaming = _devConfig[CONFIG_STAY_ON_AFTER_STREAMING].toBool(DEFAULT_IS_STAY_ON_AFTER_STREAMING);
		_isSyncOverwrite = _devConfig[CONFIG_SYNC_OVERWRITE].toBool(DEFAULT_IS_SYNC_OVERWRITE);
		_isBrightnessOverwrite = _devConfig[CONFIG_BRIGHTNESS_OVERWRITE].toBool(DEFAULT_IS_BRIGHTNESS_OVERWRITE);
		_brightness = _devConfig[CONFIG_BRIGHTNESS].toInt(BRI_MAX);

		Debug(_log, "RestoreOrigState  : %d", _isRestoreOrigState);
		Debug(_log, "Overwrite Sync.   : %d", _isSyncOverwrite);
		Debug(_log, "Overwrite Brightn.: %d", _isBrightnessOverwrite);
		Debug(_log, "Set Brightness to : %d", _brightness);


		QJsonObject segments = _devConfig[CONFIG_STREAM_SEGMENTS].toObject();
		_streamSegmentId = segments[CONFIG_STREAM_SEGMENT_ID].toInt(DEFAULT_SEGMENT_ID);

		if (_streamSegmentId > DEFAULT_SEGMENT_ID)
		{
			_isStreamToSegment = true;
		}
		_isSwitchOffOtherSegments = segments[CONFIG_SWITCH_OFF_OTHER_SEGMENTS].toBool(DEFAULT_IS_SWITCH_OFF_OTHER_SEGMENTS);

		Debug(_log, "Stream to one segment: %s", _isStreamToSegment ? "Yes" : "No");
		if (_isStreamToSegment )
		{
			Debug(_log, "Stream to segment [%d]", _streamSegmentId);
			Debug(_log, "Switch-off other segments: %s", _isSwitchOffOtherSegments ? "Yes" : "No");
		}

		isInitOK = true;
	}

	return isInitOK;
}

bool LedDeviceWled::openRestAPI()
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

		_restApi->setBasePath( API_BASE_PATH );
	}
	else
	{
		_restApi->setHost(_hostName);
		_restApi->setPort(_apiPort);
	}

	return true;
}

int LedDeviceWled::open()
{
	_isDeviceReady = false;
	this->setIsRecoverable(true);

	NetUtils::convertMdnsToIp(_log, _hostName, _apiPort);
	if ( !openRestAPI() )
	{
		return -1;
	}

	if (_isStreamDDP)
	{
		if (LedDeviceUdpDdp::open() == 0)
		{
			// Everything is OK, device is ready
			_isDeviceReady = true;
		}
	}
	else
	{
		if (LedDeviceUdpRaw::open() == 0)
		{
			// Everything is OK, device is ready
			_isDeviceReady = true;
		}
	}

	return _isDeviceReady ? 0 : -1;
}

int LedDeviceWled::close()
{
	int retval = -1;
	if (_isStreamDDP)
	{
		retval = LedDeviceUdpDdp::close();
	}
	else
	{
		retval = LedDeviceUdpRaw::close();
	}

	_restApi.reset();
	_wledInfo = QJsonObject{};
	_originalStateProperties = QJsonObject{};

	return retval;
}

QJsonObject LedDeviceWled::getUdpnObject(bool isSendOn, bool isRecvOn) const
{
	QJsonObject udpnObj
	{
		{STATE_UDPN_SEND, isSendOn},
		{STATE_UDPN_RECV, isRecvOn}
	};
	return udpnObj;
}

QJsonObject LedDeviceWled::getSegmentObject(int segmentId, bool isOn, int brightness) const
{
	QJsonObject segmentObj
	{
		{STATE_SEG_ID, segmentId},
		{STATE_ON, isOn}
	};

	if ( brightness > -1)
	{
		segmentObj.insert(STATE_BRI, brightness);
	}
	return segmentObj;
}

bool LedDeviceWled::sendStateUpdateRequest(const QJsonObject &request, const QString requestType)
{
	bool rc = true;

	_restApi->setPath(API_PATH_STATE);

	httpResponse response = _restApi->put(request);
	if ( response.error() )
	{
		QString errorReason = QString("%1 request failed with error: '%2'").arg(requestType, response.getErrorReason());
		this->setInError ( errorReason );
		rc = false;
	}
	return rc;
}

bool LedDeviceWled::isReadyForSegmentStreaming(const semver::version& version) const
{
	bool isReady{false};

	if (version.isValid())
	{
		semver::version segmentStreamingVersion{WLED_VERSION_SEGMENT_STREAMING};
		if (version < segmentStreamingVersion)
		{
			Warning(_log, "Segment streaming not supported by your WLED device version [%s], minimum version expected [%s].", _currentVersion.getVersion().c_str(), segmentStreamingVersion.getVersion().c_str());
		}
		else
		{
			Debug(_log, "Segment streaming is supported by your WLED device version [%s].", _currentVersion.getVersion().c_str());
			isReady = true;
		}
	}
	else
	{
		Error(_log, "Version provided to test for segment streaming readiness is not valid ");
	}
	return isReady;
}

bool LedDeviceWled::isReadyForDDPStreaming(const semver::version& version) const
{
	bool isReady{false};

	if (version.isValid())
	{
		semver::version ddpVersion{WLED_VERSION_DDP};
		if (version < ddpVersion)
		{
			Warning(_log, "DDP streaming not supported by your WLED device version [%s], minimum version expected [%s]. Fall back to UDP-Streaming (%d LEDs max)", _currentVersion.getVersion().c_str(), ddpVersion.getVersion().c_str(), UdpRaw::MAX_LED_NUM_RGB);
		}
		else
		{
			Debug(_log, "DDP streaming is supported by your WLED device version [%s]. No limitation in number of LEDs.", _currentVersion.getVersion().c_str());
			isReady = true;
		}
	}
	else
	{
		Error(_log, "Version provided to test for DDP streaming readiness is not valid ");
	}
	return isReady;
}

bool LedDeviceWled::powerOn()
{
	if ( !_isDeviceReady)
	{
		return false;
	}

	//Power-on WLED device
	QJsonObject cmd;
	if (_isStreamToSegment)
	{
		if (!isReadyForSegmentStreaming(_currentVersion))
		{
			return false;
		}

		if (_wledInfo[INFO_LIVESEG].toInt() == -1)
		{
			stopEnableAttemptsTimer();
			this->setInError( "Segment streaming configured, but \"Use main segment only\" in WLED Sync Interface configuration is not enabled!", false);
			return false;
		}
		else
		{
			const QJsonArray propertiesSegments = _originalStateProperties[STATE_SEG].toArray();

			bool isStreamSegmentIdFound { false };

			QJsonArray segments;
			for (const auto& segmentItem : propertiesSegments)
			{
				QJsonObject segmentObj = segmentItem.toObject();

				int segmentID = segmentObj.value(STATE_SEG_ID).toInt();
				if (segmentID == _streamSegmentId)
				{
					isStreamSegmentIdFound = true;
					int len = segmentObj.value(STATE_SEG_LEN).toInt();
					if (getLedCount() > len)
					{
						QString errorReason = QString("Too many LEDs [%1] configured for segment [%2], which supports maximum [%3] LEDs. Check your WLED setup!").arg(getLedCount()).arg(_streamSegmentId).arg(len);
						this->setInError(errorReason, false);
						return false;
					}
					else
					{
						int brightness{ -1 };
						if (_isBrightnessOverwrite)
						{
							brightness = _brightness;
						}
						segments.append(getSegmentObject(segmentID, true, brightness));
					}
				}
				else
				{
					if (_isSwitchOffOtherSegments)
					{
						segments.append(getSegmentObject(segmentID, false));
					}
				}
			}

			if (!isStreamSegmentIdFound)
			{
				QString errorReason = QString("Segment streaming to segment [%1] configured, but segment does not exist on WLED. Check your WLED setup!").arg(_streamSegmentId);
				this->setInError(errorReason, false);
				return false;
			}

			cmd.insert(STATE_SEG, segments);

			//Set segment to be streamed to
			cmd.insert(STATE_MAINSEG, _streamSegmentId);
		}
	}
	else
	{
		if (_isBrightnessOverwrite)
		{
			cmd.insert(STATE_BRI, _brightness);
		}
	}

	cmd.insert(STATE_LIVE, true);
	cmd.insert(STATE_ON, true);

	if (_isSyncOverwrite)
	{
		Debug( _log, "Disable synchronisation with other WLED devices");
		cmd.insert(STATE_UDPN, getUdpnObject(false, false));
	}

	return sendStateUpdateRequest(cmd,"Power-on");
}

bool LedDeviceWled::powerOff()
{
	trackDevice(leddevice_flow, "Power OFF") << ", is device ready :" << (_isDeviceReady ? "YES" : "NO");
	if (!_isDeviceReady)
	{
		return false;
	}

	// Write a final "Black" to have a defined outcome
	writeBlack();

	//Power-off the WLED device physically
	QJsonObject cmd;
	if (_isStreamToSegment)
	{
		QJsonArray segments;
		segments.append(getSegmentObject(_streamSegmentId, _isStayOnAfterStreaming));
		cmd.insert(STATE_SEG, segments);
	}

	cmd.insert(STATE_LIVE, false);
	cmd.insert(STATE_TRANSITIONTIME_CURRENTCALL, 0);
	cmd.insert(STATE_ON, _isStayOnAfterStreaming);

	if (_isSyncOverwrite)
	{
		Debug( _log, "Restore synchronisation with other WLED devices");
		cmd.insert(STATE_UDPN, getUdpnObject(_originalStateUdpnSend, _originalStateUdpnRecv));
	}

	return sendStateUpdateRequest(cmd,"Power-off");
}

bool LedDeviceWled::storeState()
{
	trackDevice(leddevice_flow, "Store State for") << ",is device ready:" << (_isDeviceReady ? "YES" : "NO") << ",is device on:" <<(_isOn ? "YES" : "NO");
	bool rc = true;

	if ( _isRestoreOrigState || _isSyncOverwrite || _isStreamToSegment)
	{
		_restApi->setPath("");

		httpResponse response = _restApi->get();
		if ( response.error() )
		{
			QString errorReason = QString("Retrieving device properties failed with error: '%1'").arg(response.getErrorReason());
			setInError(errorReason);
			rc = false;
		}
		else
		{
			_originalStateProperties = response.getBody().object().value(API_PATH_STATE).toObject();
			qCDebug(leddevice_properties).noquote() << "Original State Properties:" << JsonUtils::toCompact(_originalStateProperties);

			QJsonObject udpn = _originalStateProperties.value(STATE_UDPN).toObject();
			if (!udpn.isEmpty())
			{
				_originalStateUdpnSend = udpn[STATE_UDPN_SEND].toBool(false);
				_originalStateUdpnRecv = udpn[STATE_UDPN_RECV].toBool(true);
			}

			_wledInfo = response.getBody().object().value(API_PATH_INFO).toObject();
			qCDebug(leddevice_properties).noquote() << "WLED Info:" << JsonUtils::toCompact(_wledInfo);

			_currentVersion.setVersion(_wledInfo.value(INFO_VER).toString().toStdString());
		}
	}

	return rc;
}

bool LedDeviceWled::restoreState()
{
	if ( !_isRestoreOrigState )
	{
		return true;
	}

	_restApi->setPath(API_PATH_STATE);

	if (_isStreamToSegment)
	{
		const QJsonArray propertiesSegments = _originalStateProperties[STATE_SEG].toArray();
		QJsonArray segments;
		for (const auto& segmentItem : propertiesSegments)
		{
			QJsonObject segmentObj = segmentItem.toObject();

			int segmentID = segmentObj.value(STATE_SEG_ID).toInt();
			if (segmentID == _streamSegmentId)
			{
				segmentObj[STATE_ON] = _isStayOnAfterStreaming;
			}
			segments.append(segmentObj);
		}
		_originalStateProperties[STATE_SEG] = segments;
	}

	_originalStateProperties[STATE_LIVE] = false;
	_originalStateProperties[STATE_TRANSITIONTIME_CURRENTCALL] = 0;
	if (_isStayOnAfterStreaming)
	{
		_originalStateProperties[STATE_ON] = true;
	}

	httpResponse response = _restApi->put(_originalStateProperties);
	if ( response.error() )
	{
		Warning (_log, "%s restoring state failed with error: '%s'", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
	}

	return true;
}

QJsonObject LedDeviceWled::discover(const QJsonObject& /*params*/)
{
	QJsonObject devicesDiscovered;
	devicesDiscovered.insert("ledDeviceType", _activeDeviceType );

	QJsonArray deviceList;

#ifdef ENABLE_MDNS
	QString discoveryMethod("mDNS");
	deviceList = MdnsBrowser::getInstance().data()->getServicesDiscoveredJson(
					 MdnsServiceRegister::getServiceType(_activeDeviceType),
					 MdnsServiceRegister::getServiceNameFilter(_activeDeviceType),
					 DEFAULT_DISCOVER_TIMEOUT
					 );
	devicesDiscovered.insert("discoveryMethod", discoveryMethod);
#endif
	devicesDiscovered.insert("devices", deviceList);

	return devicesDiscovered;
}

void LedDeviceWled::discoverAsync(const QJsonObject& /*params*/, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

#ifdef ENABLE_MDNS
	QPointer<QObject> selfGuard(this);
	QString const activeDeviceType = _activeDeviceType;
	MdnsBrowser::getInstance()->discoverServicesAsync(
		MdnsServiceRegister::getServiceType(activeDeviceType),
		MdnsServiceRegister::getServiceNameFilter(activeDeviceType),
		DEFAULT_DISCOVER_TIMEOUT,
		context,
		[selfGuard, activeDeviceType, context, callback = std::move(callback)](QJsonArray deviceList) {
			if (selfGuard.isNull() || context.isNull())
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
	QJsonObject devicesDiscovered;
	devicesDiscovered.insert("ledDeviceType", _activeDeviceType);
	devicesDiscovered.insert("devices", QJsonArray{});
	callback(devicesDiscovered);
#endif
}

QJsonObject LedDeviceWled::getProperties(const QJsonObject& params)
{
	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName) );

	NetUtils::convertMdnsToIp(_log, _hostName, _apiPort);
	if (!openRestAPI())
	{
		return {};
	}

	QJsonObject properties;

	QString filter = params["filter"].toString("");
	_restApi->setPath(filter);

	httpResponse response = _restApi->get();
	if ( response.error() )
	{
		Warning (_log, "%s get properties failed with error: '%s'", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
	}
	else
	{
		QJsonObject propertiesDetails = response.getBody().object();

		_wledInfo = propertiesDetails.value(API_PATH_INFO).toObject();
		_currentVersion.setVersion(_wledInfo.value(INFO_VER).toString().toStdString());
		//if (!isReadyForDDPStreaming(_currentVersion) && !propertiesDetails.isEmpty())
		{
			QJsonObject maxLedNumberInfo;
			maxLedNumberInfo.insert("rgb", UdpRaw::MAX_LED_NUM_RGB);
			maxLedNumberInfo.insert("rgbw", UdpRaw::MAX_LED_NUM_RGBW);
			propertiesDetails.insert("maxLedCount", maxLedNumberInfo);
		}
		properties.insert("properties", propertiesDetails);
	}

	return properties;
}

void LedDeviceWled::getPropertiesAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;
	QString const filter = params["filter"].toString("");

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	QPointer<QObject> selfGuard(this);
	LedDeviceWled* self = this;
	NetUtils::convertMdnsToIpAsync(_log, _hostName, _apiPort, QAbstractSocket::AnyIPProtocol, context,
		[selfGuard, self, filter, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int resolvedPort) {
			if (selfGuard.isNull() || context.isNull())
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
			self->_restApi->getAsync(context, [selfGuard, self, context, callback](const httpResponse& response) {
				if (selfGuard.isNull() || context.isNull())
				{
					return;
				}
				QJsonObject properties;
				if (response.error())
				{
					Warning(self->_log, "%s get properties failed with error: '%s'", QSTRING_CSTR(self->_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
				}
				else
				{
					QJsonObject propertiesDetails = response.getBody().object();
					self->_wledInfo = propertiesDetails.value(API_PATH_INFO).toObject();
					self->_currentVersion.setVersion(self->_wledInfo.value(INFO_VER).toString().toStdString());
					QJsonObject maxLedNumberInfo;
					maxLedNumberInfo.insert("rgb", UdpRaw::MAX_LED_NUM_RGB);
					maxLedNumberInfo.insert("rgbw", UdpRaw::MAX_LED_NUM_RGBW);
					propertiesDetails.insert("maxLedCount", maxLedNumberInfo);
					properties.insert("properties", propertiesDetails);
				}
				callback(properties);
			});
		});
}

void LedDeviceWled::identify(const QJsonObject& params)
{
	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName) );

	NetUtils::convertMdnsToIp(_log, _hostName, _apiPort);
	if ( !openRestAPI() )
	{
		return;
	}

	_isRestoreOrigState = true;
	storeState();

	QJsonObject cmd;

	cmd.insert(STATE_ON, true);
	cmd.insert(STATE_LOR, 1);

	_streamSegmentId = params[CONFIG_STREAM_SEGMENT_ID].toInt(0);

	QJsonObject segment;
	segment = getSegmentObject(_streamSegmentId, true, BRI_MAX);
	segment.insert(STATE_SEG_FX, 25);
	segment.insert(STATE_SEG_SX, 128);

	QJsonArray segments;
	segments.append(segment);
	cmd.insert(STATE_SEG, segments);

	sendStateUpdateRequest(cmd,"Identify");

	wait(DEFAULT_IDENTIFY_TIME);

	restoreState();
}

void LedDeviceWled::identifyAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceVoidCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	_hostName = params[CONFIG_HOST].toString("");
	_apiPort = API_DEFAULT_PORT;
	_streamSegmentId = params[CONFIG_STREAM_SEGMENT_ID].toInt(0);

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	QPointer<QObject> selfGuard(this);
	LedDeviceWled* self = this;
	NetUtils::convertMdnsToIpAsync(_log, _hostName, _apiPort, QAbstractSocket::AnyIPProtocol, context,
		[selfGuard, self, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int resolvedPort) {
			if (selfGuard.isNull() || context.isNull())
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

			self->_isRestoreOrigState = true;
			self->_restApi->clearPath();
			self->_restApi->getAsync(context, [selfGuard, self, context, callback](const httpResponse& storeResponse) {
				if (selfGuard.isNull() || context.isNull())
				{
					return;
				}
				if (!storeResponse.error())
				{
					self->_originalStateProperties = storeResponse.getBody().object().value(API_PATH_STATE).toObject();
					QJsonObject udpn = self->_originalStateProperties.value(STATE_UDPN).toObject();
					if (!udpn.isEmpty())
					{
						self->_originalStateUdpnSend = udpn[STATE_UDPN_SEND].toBool(false);
						self->_originalStateUdpnRecv = udpn[STATE_UDPN_RECV].toBool(true);
					}
					self->_wledInfo = storeResponse.getBody().object().value(API_PATH_INFO).toObject();
					self->_currentVersion.setVersion(self->_wledInfo.value(INFO_VER).toString().toStdString());
				}

				QJsonObject cmd;
				cmd.insert(STATE_ON, true);
				cmd.insert(STATE_LOR, 1);
				QJsonObject segment = self->getSegmentObject(self->_streamSegmentId, true, BRI_MAX);
				segment.insert(STATE_SEG_FX, 25);
				segment.insert(STATE_SEG_SX, 128);
				QJsonArray segments;
				segments.append(segment);
				cmd.insert(STATE_SEG, segments);

				self->_restApi->setPath(API_PATH_STATE);
				self->_restApi->putAsync(cmd, context, [selfGuard, self, context, callback](const httpResponse& response) {
					if (selfGuard.isNull() || context.isNull())
					{
						return;
					}
					if (response.error())
					{
						Warning(self->_log, "%s Identify failed with error: '%s'", QSTRING_CSTR(self->_activeDeviceType), QSTRING_CSTR(response.getErrorReason()));
					}

					QTimer::singleShot(DEFAULT_IDENTIFY_TIME, context.data(), [selfGuard, self, context, callback]() {
						if (selfGuard.isNull() || context.isNull())
						{
							return;
						}
						if (!self->_isRestoreOrigState)
						{
							callback();
							return;
						}
						self->_restApi->setPath(API_PATH_STATE);
						if (self->_isStreamToSegment)
						{
							const QJsonArray propertiesSegments = self->_originalStateProperties[STATE_SEG].toArray();
							QJsonArray segs;
							for (const auto& segmentItem : propertiesSegments)
							{
								QJsonObject segmentObj = segmentItem.toObject();
								if (segmentObj.value(STATE_SEG_ID).toInt() == self->_streamSegmentId)
								{
									segmentObj[STATE_ON] = self->_isStayOnAfterStreaming;
								}
								segs.append(segmentObj);
							}
							self->_originalStateProperties[STATE_SEG] = segs;
						}
						self->_originalStateProperties[STATE_LIVE] = false;
						self->_originalStateProperties[STATE_TRANSITIONTIME_CURRENTCALL] = 0;
						if (self->_isStayOnAfterStreaming)
						{
							self->_originalStateProperties[STATE_ON] = true;
						}
						self->_restApi->putAsync(self->_originalStateProperties, context, [selfGuard, self, context, callback](const httpResponse& restoreResponse) {
							if (selfGuard.isNull() || context.isNull())
							{
								return;
							}
							if (restoreResponse.error())
							{
								Warning(self->_log, "%s restoring state failed with error: '%s'", QSTRING_CSTR(self->_activeDeviceType), QSTRING_CSTR(restoreResponse.getErrorReason()));
							}
							callback();
						});
					});
				});
			});
		});
}

int LedDeviceWled::write(const QVector<ColorRgb> &ledValues)
{
	int rc {0};

	if (_isStreamDDP)
	{
		rc = LedDeviceUdpDdp::write(ledValues);
	}
	else
	{
		rc = LedDeviceUdpRaw::write(ledValues);
	}

	return rc;
}
