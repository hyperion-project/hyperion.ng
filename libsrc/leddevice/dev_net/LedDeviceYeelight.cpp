#include "LedDeviceYeelight.h"

#include <chrono>
#include <thread>

// Qt includes
#include <QEventLoop>

#include <QtNetwork>
#include <QTcpServer>
#include <QColor>
#include <QDateTime>

#include <ssdp/SSDPDiscover.h>
#include <utils/QStringUtils.h>

// mDNS net utils
#include <mdns/MdnsNetUtils.h>

// Constants
namespace {

constexpr std::chrono::milliseconds WRITE_TIMEOUT{1000};		 // device write timeout in ms
constexpr std::chrono::milliseconds READ_TIMEOUT{1000};			 // device read timeout in ms
constexpr std::chrono::milliseconds CONNECT_TIMEOUT{1000};		 // device connect timeout in ms
constexpr std::chrono::milliseconds CONNECT_STREAM_TIMEOUT{1000}; // device streaming connect timeout in ms

const bool TEST_CORRELATION_IDS  = false; //Ignore, if yeelight sends responses in different order as request commands

// Configuration settings
const char CONFIG_HOST[] = "host";
const char CONFIG_PORT[] = "port";

const char CONFIG_LIGHTS [] = "lights";

const char CONFIG_COLOR_MODEL [] = "colorModel";
const char CONFIG_TRANS_EFFECT [] = "transEffect";
const char CONFIG_TRANS_TIME [] = "transTime";
const char CONFIG_EXTRA_TIME_DARKNESS[] = "extraTimeDarkness";

const char CONFIG_BRIGHTNESS_MIN[] = "brightnessMin";
const char CONFIG_BRIGHTNESS_SWITCHOFF[] = "brightnessSwitchOffOnMinimum";
const char CONFIG_BRIGHTNESS_MAX[] = "brightnessMax";
const char CONFIG_BRIGHTNESSFACTOR[] = "brightnessFactor";

const char CONFIG_RESTORE_STATE[] = "restoreOriginalState";

const char CONFIG_QUOTA_WAIT_TIME[] = "quotaWait";

// Yeelights API
const int API_DEFAULT_PORT = 55443;
const quint16 API_DEFAULT_QUOTA_WAIT_TIME = 1000;

// Yeelight API Command
const char API_COMMAND_ID[] = "id";
const char API_COMMAND_METHOD[] = "method";
const char API_COMMAND_PARAMS[] = "params";
const char API_COMMAND_PROPS[] = "props";

const char API_PARAM_CLASS_COLOR[] = "color";
const char API_PARAM_CLASS_HSV[] = "hsv";

const char API_PROP_NAME[] = "name";
const char API_PROP_MODEL[] = "model";
const char API_PROP_FWVER[] = "fw_ver";

const char API_PROP_POWER[] = "power";
const char API_PROP_MUSIC[] = "music_on";
const char API_PROP_RGB[] = "rgb";
const char API_PROP_CT[] = "ct";
const char API_PROP_COLORFLOW[] = "cf";
const char API_PROP_BRIGHT[] = "bright";

// List of Result Information
const char API_RESULT_ID[] = "id";
const char API_RESULT[] = "result";

// List of Error Information
const char API_ERROR[] = "error";
const char API_ERROR_CODE[] = "code";
const char API_ERROR_MESSAGE[] = "message";

// Yeelight ssdp services
const char SSDP_ID[] = "wifi_bulb";
const char SSDP_FILTER[] = "yeelight(.*)";
const char SSDP_FILTER_HEADER[] = "Location";
const quint16 SSDP_PORT = 1982;

} //End of constants

YeelightLight::YeelightLight( QSharedPointer<Logger> log, const QString &hostName, quint16 port = API_DEFAULT_PORT)
	:_log(log)
	  ,_isInError(false)
	  ,_hostName (hostName)
	  ,_port(port)
	  ,_tcpSocket(nullptr)
	  ,_tcpStreamSocket(nullptr)
	  ,_correlationID(0)
	  ,_lastWriteTime(QDateTime::currentMSecsSinceEpoch())
	  ,_lastColorRgbValue(0)
	  ,_transitionEffect(API_EFFECT_SMOOTH)
	  ,_transitionDuration(Yeelight::API_PARAM_DURATION.count())
	  ,_extraTimeDarkness(Yeelight::API_PARAM_EXTRA_TIME_DARKNESS.count())
	  ,_brightnessMin(0)
	  ,_isBrightnessSwitchOffMinimum(false)
	  ,_brightnessMax(100)
	  ,_brightnessFactor(1.0)
	  ,_transitionEffectParam(Yeelight::API_PARAM_EFFECT_SMOOTH)
	  ,_waitTimeQuota(API_DEFAULT_QUOTA_WAIT_TIME)
	  ,_isOn(false)
	  ,_isInMusicMode(false)
{
	_name = hostName;
}

void YeelightLight::setHostname( const QString &hostName, quint16 port = API_DEFAULT_PORT )
{
	_hostName = hostName;
	_port =port;
}

void YeelightLight::setStreamSocket(QTcpSocket* socket)
{
    if (socket != nullptr)
    {
        socket->setParent(nullptr);
    }

    _tcpStreamSocket.reset(socket);
}

bool YeelightLight::open()
{
	_isInError = false;

	if ( _tcpSocket.isNull() )
	{
		_tcpSocket.reset(new QTcpSocket());
	}

	if ( _tcpSocket->state() == QAbstractSocket::ConnectedState )
	{
		qCDebug(leddevice_flow) << "YeelightLight::open() Device is already connected, skip opening:" << _tcpSocket->state();
		return true;
	}

	NetUtils::convertMdnsToIp(_log, _hostName);
	_tcpSocket->connectToHost( _hostName, _port);

	if ( !_tcpSocket->waitForConnected( CONNECT_TIMEOUT.count() ) )
		{
		this->setInError( _tcpSocket->errorString() );
		return false;
	}

	if ( _tcpSocket->state() != QAbstractSocket::ConnectedState )
	{
		this->setInError( _tcpSocket->errorString() );
		return false;
	}

	qCDebug(leddevice_flow) << "Successfully opened Yeelight:" << _hostName;

	return true;
}

bool YeelightLight::close()
{
	if ( !_tcpSocket.isNull() )
	{
		// Test, if device requires closing
		if ( _tcpSocket->isOpen() )
		{
			qCDebug(leddevice_flow) << "Close Yeelight:" << _hostName;
			_tcpSocket->close();
			// Everything is OK -> device is closed
		}
	}

	if ( !_tcpStreamSocket.isNull() )
	{
		// Test, if stream socket requires closing
		if ( _tcpStreamSocket->isOpen() )
		{
			qCDebug(leddevice_flow) << "Close stream Yeelight:" << _hostName;
			_tcpStreamSocket->close();
		}
	}
	return true;
}

int YeelightLight::writeCommand( const QJsonDocument &command, bool ignoreErrors )
{
	QJsonArray result;
	return writeCommand(command, result, ignoreErrors );
}

int YeelightLight::writeCommand( const QJsonDocument &command, QJsonArray &result, bool ignoreErrors )
{
	qCDebug(leddevice_flow) << "isON[" << _isOn << "], isInMusicMode[" << _isInMusicMode << "]";
	qCDebug(leddevice_write) << "Command:" << command.toJson(QJsonDocument::Compact);

	int rc = -1;

	if ( ! _isInError && _tcpSocket->isOpen() )
	{
		qint64 bytesWritten = _tcpSocket->write( command.toJson(QJsonDocument::Compact) + "\r\n");
		if (bytesWritten == -1 )
		{
			this->setInError( QString ("Write Error: %1").arg(_tcpSocket->errorString()) );
		}
		else
		{
			if ( ! _tcpSocket->waitForBytesWritten(WRITE_TIMEOUT.count()) )
			{
				QString errorReason = QString ("(%1) %2").arg(_tcpSocket->error()).arg( _tcpSocket->errorString());
				qCDebug(leddevice_write) << "Error:" << "bytesWritten: [" << bytesWritten << "], " << errorReason;
				this->setInError ( errorReason );
			}
			else
			{
				qCDebug(leddevice_write) << "Success:" << "Bytes written   [" << bytesWritten << "]";

				// Avoid to overrun the Yeelight Command Quota
				qint64 elapsedTime = QDateTime::currentMSecsSinceEpoch() - _lastWriteTime;

				if ( elapsedTime < _waitTimeQuota )
				{
					int waitTime = _waitTimeQuota;
					qCDebug(leddevice_write) << "Wait:" << waitTime << "ms, elapsedTime:" << static_cast<int>(elapsedTime) << "ms < quotaTime:" << _waitTimeQuota << "ms";

					// Wait time (in ms) before doing next write to not overrun Yeelight command quota
					std::this_thread::sleep_for(std::chrono::milliseconds(_waitTimeQuota));
				}
			}

			if ( _tcpSocket->waitForReadyRead(READ_TIMEOUT.count()) )
			{
				do
				{
					qCDebug(leddevice_write) << "Reading:" << "Bytes available [" << _tcpSocket->bytesAvailable() << "]";
					while ( _tcpSocket->canReadLine() )
					{
						QByteArray response = _tcpSocket->readLine();

						YeelightResponse yeeResponse = handleResponse( _correlationID, response );
						switch ( yeeResponse.error() ) {

						case YeelightResponse::API_REPLY::API_NOTIFICATION:
							rc=0;
							break;
						case YeelightResponse::API_REPLY::API_OK:
							result = yeeResponse.getResult();
							rc=0;
							break;
						case YeelightResponse::API_REPLY::API_ERROR:
							result = yeeResponse.getResult();
							QString errorReason = QString ("(%1) %2").arg(yeeResponse.getErrorCode()).arg( yeeResponse.getErrorReason() );
							if ( yeeResponse.getErrorCode() != -1)
							{
								if (!ignoreErrors)
								{
									this->setInError ( errorReason );
									rc =-1;
								}
								else
								{
									qCDebug(leddevice_write) << "Ignore Error:" << errorReason;
									rc = 0;
								}
							}
							else
							{
								//(-1) client quota exceeded
								qCDebug(leddevice_write) << "writeCommand():" << errorReason;
								rc = -2;
							}
							break;
						}
					}
					qCDebug(leddevice_write) << "Trying to read more responses";
				}
				while ( _tcpSocket->waitForReadyRead(500) );
			}

			qCDebug(leddevice_write) << "No more responses available";
		}

		//In case of no error or quota exceeded, update late write time avoiding immediate next write
		if ( rc == 0 || rc == -2 )
		{
			_lastWriteTime = QDateTime::currentMSecsSinceEpoch();
		}
	}
	else
	{
		qCDebug(leddevice_write) << "Skip write. Device is in error";
	}

	qCDebug(leddevice_write) << "writeCommand() rc:" << rc;
	return rc;
}

bool YeelightLight::streamCommand( const QJsonDocument &command )
{
	// ToDo: Wofür gibt es isON, wenn es beim StreamCommand nicht verwendet wird?
	qCDebug(leddevice_write) << "streamCommand():" << command;

	bool rc = false;

	if ( ! _isInError && _tcpStreamSocket->isOpen() )
	{
		qint64 bytesWritten = _tcpStreamSocket->write( command.toJson(QJsonDocument::Compact) + "\r\n");
		if (bytesWritten == -1 )
		{
			this->setInError( QString ("Streaming Error %1").arg(_tcpStreamSocket->errorString()) );
		}
		else
		{
			if ( ! _tcpStreamSocket->waitForBytesWritten(WRITE_TIMEOUT.count()) )
			{
				int error = _tcpStreamSocket->error();
				QString errorReason = QString ("(%1) %2").arg(error).arg( _tcpStreamSocket->errorString());
				qCDebug(leddevice_write) << "Error:" << "bytesWritten: [" << bytesWritten << "], " << errorReason;

				if ( error == QAbstractSocket::RemoteHostClosedError )
				{
					qCDebug(leddevice_write) << "streamCommand():" << "RemoteHostClosedError -  Give it a retry";
					_isInMusicMode = false;
					rc = true;
				}
				else
				{
						this->setInError ( errorReason );
				}
			}
			else
			{
				qCDebug(leddevice_write) << "Success:" << "Bytes written   [" << bytesWritten << "]";
				rc = true;
			}
		}
	}
	else
	{
		qCDebug(leddevice_write) << "Skip write. Device is in error";
	}
	return rc;
}

YeelightResponse YeelightLight::handleResponse(int correlationID, QByteArray const &response )
{
	YeelightResponse yeeResponse;
	QString errorReason;

	QJsonParseError error;
	QJsonDocument jsonDoc = QJsonDocument::fromJson(response, &error);

	if (error.error != QJsonParseError::NoError)
	{
		yeeResponse.setErrorCode (-10000);
		yeeResponse.setErrorReason( "Got invalid response" );
	}
	else
	{
		QString strJson(jsonDoc.toJson(QJsonDocument::Compact));

		QJsonObject jsonObj = jsonDoc.object();

		if ( !jsonObj[API_COMMAND_METHOD].isNull() )
		{
			yeeResponse.setError(YeelightResponse::API_REPLY::API_NOTIFICATION);
			yeeResponse.setResult( QJsonArray() );
			// Do process notifications only for debugging
			if (leddevice_control().isDebugEnabled())
			{
				qCDebug(leddevice_control).noquote() << "Notification found : " << JsonUtils::toCompact(jsonObj[API_COMMAND_METHOD]);

				QString method = jsonObj[API_COMMAND_METHOD].toString();

				if ( method == API_COMMAND_PROPS )
				{

					if ( jsonObj.contains(API_COMMAND_PARAMS) && jsonObj[API_COMMAND_PARAMS].isObject() )
					{
						QVariantMap paramsMap = jsonObj[API_COMMAND_PARAMS].toVariant().toMap();

						// Loop over all children.
						for (const QString & property : paramsMap.keys())
						{
							QString value = paramsMap[property].toString();
							qCDebug(leddevice_control) << QString("Notification ID: [%1]:[%2]").arg(property, value);
						}
					}
				}
				else
				{
					qCDebug(leddevice_control) << "Invalid notification message: " << jsonObj;
					yeeResponse.setError(YeelightResponse::API_REPLY::API_ERROR);
				}
			}
		}
		else
		{
			int id = jsonObj[API_RESULT_ID].toInt();
			if ( id != correlationID && TEST_CORRELATION_IDS)
			{
				errorReason = QString ("%1| API is out of sync, received ID [%2], expected [%3]").
							  arg( _name ).arg( id ).arg( correlationID );

				yeeResponse.setErrorCode (-11000);
				yeeResponse.setErrorReason( errorReason );

				this->setInError ( errorReason );
			}
			else
			{

				if ( jsonObj.contains(API_RESULT) && jsonObj[API_RESULT].isArray() )
				{
					// API call returned an result
					yeeResponse.setResult( jsonObj[API_RESULT].toArray() );

					// Break down result only for debugging
					if ( leddevice_control().isDebugEnabled() )
					{
						// Debug output
						if(!yeeResponse.getResult().empty())
						{
							for(const QJsonValueRef item : yeeResponse.getResult())
							{
								qCDebug(leddevice_control) << "Result:" << item;
							}
						}
					}
				}
				else
				{
					yeeResponse.setError(YeelightResponse::API_REPLY::API_ERROR);
					if ( jsonObj.contains(API_ERROR) && jsonObj[API_ERROR].isObject() )
					{
						QVariantMap errorMap = jsonObj[API_ERROR].toVariant().toMap();

						yeeResponse.setErrorCode (errorMap.value(API_ERROR_CODE).toInt());
						yeeResponse.setErrorReason( errorMap.value(API_ERROR_MESSAGE).toString() );
					}
					else
					{
						yeeResponse.setErrorCode (-10010);
						yeeResponse.setErrorReason( "No valid result message" );
						qCDebug(leddevice_control) << "Reply:" << strJson;
					}
				}
			}
		}
	}
	qCDebug(leddevice_control) << "yeeResponse.error:" << static_cast<int>(yeeResponse.error())
								<< ", yeeResponse.getErrorCode():" << yeeResponse.getErrorCode()
								<< ", yeeResponse.getErrorReason():" << yeeResponse.getErrorReason();
	return yeeResponse;
}

void YeelightLight::setInError(const QString& errorMsg)
{
	_isInError = true;
	Error(_log, "Yeelight device '%s' signals error: '%s'", QSTRING_CSTR( _name ), QSTRING_CSTR(errorMsg));
}

QJsonDocument YeelightLight::getCommand(const QString &method, const QJsonArray &params)
{
	//Increment Correlation-ID
	++_correlationID;

	QJsonObject obj;
	obj.insert(API_COMMAND_ID,_correlationID);
	obj.insert(API_COMMAND_METHOD,method);
	obj.insert(API_COMMAND_PARAMS,params);

	return QJsonDocument(obj);
}

QJsonObject YeelightLight::getProperties()
{
	QJsonObject properties;

	//All properties
	QJsonArray propertyList = {"power","bright","ct","rgb","hue","sat","color_mode","flowing","delayoff","music_on","name","bg_power","bg_flowing","bg_ct","bg_bright","bg_hue","bg_sat","bg_rgb","nl_br","active_mode" };

	QJsonDocument command = getCommand( Yeelight::API_METHOD_GETPROP, propertyList );

	QJsonArray result;

	if ( writeCommand( command, result ) > -1 )
	{
		if( !result.empty())
		{
			int i = 0;
			for(const QJsonValueRef item : result)
			{
				qCDebug(leddevice_properties).noquote() << "Property:" << propertyList.at(i) << "=" << JsonUtils::toCompact(item);
				properties.insert( propertyList.at(i).toString(), item );
				++i;
			}
		}
	}

	qCDebug(leddevice_properties).noquote() << JsonUtils::toCompact(properties);
	return properties;
}

bool YeelightLight::identify()
{
	bool rc = true;

	/*
	count		6, total number of visible state changing before color flow is stopped
	action		0, 0 means smart LED recover to the state before the color flow started

	Duration:	500, Gradual change timer sleep-time, in milliseconds
	Mode:		1, color
	Value:		100, RGB value when mode is 1 (blue)
	Brightness:	100, Brightness value

	Duration:	500
	Mode:		1
	Value:		16711696 (red)
	Brightness:	10
	*/
	QJsonArray colorflowParams = { API_PROP_COLORFLOW, 6, 0, "500,1,100,100,500,1,16711696,10"};

	QJsonDocument command = getCommand( Yeelight::API_METHOD_SETSCENE, colorflowParams );

	if ( writeCommand( command ) < 0 )
	{
		rc= false;
	}
	return rc;
}

bool YeelightLight::isInMusicMode(bool deviceCheck)
{
	bool inMusicMode = false;

	if ( deviceCheck )
	{
		// Get status from device directly
		QJsonArray propertylist = { API_PROP_MUSIC };

		QJsonDocument command = getCommand( Yeelight::API_METHOD_GETPROP, propertylist );

		QJsonArray result;

		if ( writeCommand( command, result ) >= 0 )
		{
			if( !result.empty())
			{
				inMusicMode = result.at(0).toString() == "1";
			}
		}
	}
	else
	{
		// Test indirectly avoiding command quota
		if ( !_tcpStreamSocket.isNull() )
		{
			if ( _tcpStreamSocket->state() == QAbstractSocket::ConnectedState )
			{
				qCDebug(leddevice_flow) << "isInMusicMode: Yes, as socket is in ConnectedState";
				inMusicMode = true;
			}
			else
			{
				qCDebug(leddevice_flow) << "isInMusicMode: No, StreamSocket state:" << _tcpStreamSocket->state();
			}
		}
	}
	_isInMusicMode = inMusicMode;

	qCDebug(leddevice_flow) << "isInMusicMode:" << _isInMusicMode;

	return _isInMusicMode;
}

void YeelightLight::mapProperties(const QJsonObject &properties)
{
	if ( _name.isEmpty() )
	{
		_name = properties.value(API_PROP_NAME).toString();
		if ( _name.isEmpty() )
		{
			_name = _hostName;
		}
	}
	_model	= properties.value(API_PROP_MODEL).toString();
	_fw_ver	= properties.value(API_PROP_FWVER).toString();

	_power	= properties.value(API_PROP_POWER).toString();
	_colorRgbValue = properties.value(API_PROP_RGB).toString().toInt();
	_bright	= properties.value(API_PROP_BRIGHT).toString().toInt();
	_ct		= properties.value(API_PROP_CT).toString().toInt();
}

void YeelightLight::storeState()
{
	_originalStateProperties = this->getProperties();
	mapProperties( _originalStateProperties );
}

bool YeelightLight::restoreState()
{
	bool rc = false;

	QJsonArray paramlist = { API_PARAM_CLASS_COLOR, _colorRgbValue, _bright };

	if ( _isInMusicMode )
	{
		rc = streamCommand( getCommand( Yeelight::API_METHOD_SETSCENE, paramlist ) );
	}
	else
	{
		if ( writeCommand( getCommand( Yeelight::API_METHOD_SETSCENE, paramlist ) ) >= 0 )
		{
			rc = true;
		}
	}
	return rc;
}

bool YeelightLight::setPower(bool on)
{
	return setPower( on, _transitionEffect, _transitionDuration);
}

bool YeelightLight::setPower(bool on, YeelightLight::API_EFFECT effect, int duration, API_MODE mode)
{
	bool rc = false;
	qCDebug(leddevice_control) << "setPower(): on=" << on << ", isON=" << _isOn << ", isInMusicMode=" << _isInMusicMode;

	// Disable music mode to get power-off command executed
	if ( !on && _isInMusicMode )
	{
		if ( _tcpStreamSocket != nullptr )
		{
			_tcpStreamSocket->close();
		}
	}
	else
	{
		if ( !_isInMusicMode && isInMusicMode(true) )
		{
			setMusicMode(false);
		}
	}

	QString powerParam = on ? Yeelight::API_METHOD_POWER_ON : Yeelight::API_METHOD_POWER_OFF;
	QString effectParam = effect == YeelightLight::API_EFFECT_SMOOTH ? Yeelight::API_PARAM_EFFECT_SMOOTH : Yeelight::API_PARAM_EFFECT_SUDDEN;

	QJsonArray paramlist = { powerParam, effectParam, duration, mode };

	// If power off was successful, automatically music-mode is off too
	if (  writeCommand( getCommand( Yeelight::API_METHOD_POWER, paramlist ) ) > -1 )
	{
		_isOn = on;
		if ( !on )
		{
			_isInMusicMode = false;
		}
		rc =true;
	}

	qCDebug(leddevice_control) << "setPower() rc" << rc << ", isON=" << _isOn << ", isInMusicMode=" << _isInMusicMode;

	return rc;
}

bool YeelightLight::setColorRGB(const ColorRgb &color)
{
	bool rc = true;

	int colorParam = (color.red * 65536) + (color.green * 256) + color.blue;

	if ( colorParam == 0 )
	{
		colorParam = 1;
	}

	if ( colorParam != _lastColorRgbValue )
	{
		int bri = std::max( { color.red, color.green, color.blue } ) * 100 / 255;
		int duration = _transitionDuration;

		if ( bri < _brightnessMin )
		{
			if ( _isBrightnessSwitchOffMinimum )
			{
				qCDebug(leddevice_flow) << "Set Color RGB: Turn off, brightness [" << bri << "] < _brightnessMin [" << _brightnessMin << "], _isBrightnessSwitchOffMinimum [" << static_cast<int>(_isBrightnessSwitchOffMinimum ) << "]";
				// Set brightness to 0
				bri = 0;
				duration = _transitionDuration + _extraTimeDarkness;
			}
			else
			{
				//If not switchOff on MinimumBrightness, avoid switch-off
				qCDebug(leddevice_flow) << "Set Color RGB: Set brightness[" << bri << "] to minimum brightness [" << _brightnessMin << "], if not _isBrightnessSwitchOffMinimum [" << static_cast<int>(_isBrightnessSwitchOffMinimum ) << "]";
				bri = _brightnessMin;
			}
		}
		else
		{
			bri = ( qMin( _brightnessMax, static_cast<int> (_brightnessFactor * qMax( _brightnessMin, bri ) ) ) );
		}

		qCDebug(leddevice_control) << QString("Set Color RGB: {%1,%2,%3} -> [%4], [%5], [%6], [%7]")
											.arg(color.red).arg(color.green).arg(color.blue)
											.arg(colorParam).arg(bri)
											.arg(_transitionEffect).arg(duration);
		QJsonArray paramlist = { API_PARAM_CLASS_COLOR, colorParam, bri };

		// Only add transition effect and duration, if device smoothing is configured (older FW do not support this parameters in set_scene
		if ( _transitionEffect == YeelightLight::API_EFFECT_SMOOTH )
		{
			  paramlist << _transitionEffectParam << duration;
		}

		bool writeOK = false;
		if ( _isInMusicMode )
		{
			writeOK = streamCommand( getCommand( Yeelight::API_METHOD_SETSCENE, paramlist ) );
		}
		else
		{
			if ( writeCommand( getCommand( Yeelight::API_METHOD_SETSCENE, paramlist ) ) >= 0 )
			{
				writeOK = true;
			}
		}
		if ( writeOK )
		{
			_lastColorRgbValue = colorParam;
		}
		else
		{
			rc = false;
		}
	}
	return rc;
}

bool YeelightLight::setColorHSV(const ColorRgb &colorRGB)
{
	bool rc = true;

	QColor color(colorRGB.red, colorRGB.green, colorRGB.blue);

	if ( color != _color )
	{
		int hue;
		int sat;
		int bri;
		int duration = _transitionDuration;

		color.getHsv( &hue, &sat, &bri);

		//Align to Yeelight number ranges (hue: 0-359, sat: 0-100, bri: 0-100)
		if ( hue == -1)
		{
			hue = 0;
		}
		sat = sat * 100 / 255;
		bri = bri * 100 / 255;

		if ( bri < _brightnessMin )
		{
			if ( _isBrightnessSwitchOffMinimum )
			{
				qCDebug(leddevice_flow) << "Set Color HSV: Turn off, brightness [" << bri << "] < _brightnessMin [" << _brightnessMin << "], _isBrightnessSwitchOffMinimum [" << static_cast<int>(_isBrightnessSwitchOffMinimum ) << "]";
				// Set brightness to 0
				bri = 0;
				duration = _transitionDuration + _extraTimeDarkness;
			}
			else
			{
				//If not switchOff on MinimumBrightness, avoid switch-off
				qCDebug(leddevice_flow) << "Set Color HSV: Set brightness[" << bri << "] to minimum brightness [" << _brightnessMin << "], if not _isBrightnessSwitchOffMinimum [" << static_cast<int>(_isBrightnessSwitchOffMinimum ) << "]";
				bri = _brightnessMin;
			}
		}
		else
		{
			bri = ( qMin( _brightnessMax, static_cast<int> (_brightnessFactor * qMax( _brightnessMin, bri ) ) ) );
		}
		qCDebug	(leddevice_control) << QString("Set Color HSV: {%1,%2,%3} -> [%4], [%5]")
											.arg(hue).arg(sat).arg(bri)
											.arg(_transitionEffect).arg(duration);
		QJsonArray paramlist = { API_PARAM_CLASS_HSV, hue, sat, bri };

		// Only add transition effect and duration, if device smoothing is configured (older FW do not support this parameters in set_scene
		if ( _transitionEffect == YeelightLight::API_EFFECT_SMOOTH )
		{
			paramlist << _transitionEffectParam << duration;
		}

		bool writeOK=false;
		if ( _isInMusicMode )
		{
			writeOK = streamCommand( getCommand( Yeelight::API_METHOD_SETSCENE, paramlist ) );
		}
		else
		{
			if ( writeCommand( getCommand( Yeelight::API_METHOD_SETSCENE, paramlist ) ) >= 0 )
			{
				writeOK = true;
			}
		}

		if ( writeOK )
		{
			_isOn = true;
			if ( bri == 0 )
			{
				_isOn = false;
				_isInMusicMode = false;
			}
			_color = color;
		}
		else
		{
			rc = false;
		}
	}
	else
	{
		// Skip update. Same Color as before
	}

	qCDebug(leddevice_control) << "setColorHSV() rc:" << rc << ", isON[" << _isOn << "], isInMusicMode[" << _isInMusicMode << "]";
	return rc;
}


void YeelightLight::setTransitionEffect(YeelightLight::API_EFFECT effect, int duration)
{
	if( effect != _transitionEffect )
	{
		_transitionEffect = effect;
		_transitionEffectParam = effect == YeelightLight::API_EFFECT_SMOOTH ? Yeelight::API_PARAM_EFFECT_SMOOTH : Yeelight::API_PARAM_EFFECT_SUDDEN;
	}

	if( duration != _transitionDuration )
	{
		_transitionDuration = duration;
	}
}

void YeelightLight::setBrightnessConfig(int min, int max, bool switchoff, int extraTime, double factor)
{
	_brightnessMin = min;
	_isBrightnessSwitchOffMinimum = switchoff;
	_brightnessMax = max;
	_brightnessFactor = factor;
	_extraTimeDarkness = extraTime;
}

bool YeelightLight::setMusicMode(bool on, int port)
{
    bool rc = false;

    QJsonArray paramlist = { on ? Yeelight::API_METHOD_MUSIC_MODE_ON
                                : Yeelight::API_METHOD_MUSIC_MODE_OFF };

    if (on)
    {
        if (_tcpSocket.isNull() ||
            _tcpSocket->state() != QAbstractSocket::ConnectedState)
        {
            setInError("Cannot enable music mode: Yeelight TCP socket is not connected");
            return false;
        }

        // Use the local address selected by the OS for the connection to this bulb.
        const QHostAddress callbackAddress = _tcpSocket->localAddress();

        if (callbackAddress.isNull() ||
            callbackAddress.protocol() != QAbstractSocket::IPv4Protocol)
        {
            setInError(QString("Cannot enable music mode: Invalid callback IPv4 address [%1]")
                           .arg(callbackAddress.toString()));
            return false;
        }

        if (port <= 0)
        {
            setInError("Cannot enable music mode: Invalid callback port");
            return false;
        }

		qCDebug(leddevice_flow) << "Enabling music mode for bulb"
		                        << _hostName
		                        << "using callback"
		                        << callbackAddress.toString()
		                        << ":" << port;

		paramlist << callbackAddress.toString() << port;
    }

    // Music mode is enabled only if the command succeeds and the quota is not exceeded.
    if (writeCommand(getCommand(Yeelight::API_METHOD_MUSIC_MODE, paramlist)) > -1)
    {
        _isInMusicMode = on;
        rc = true;
    }

    qCDebug(leddevice_flow) << "setMusicMode() rc:" << rc
                            << ", isInMusicMode:" << _isInMusicMode;

    return rc;
}

//---------------------------------------------------------------------------------

LedDeviceYeelight::LedDeviceYeelight(const QJsonObject &deviceConfig)
	: LedDevice(deviceConfig)
	  ,_lightsCount (0)
	  ,_outputColorModel(0)
	  ,_transitionEffect(YeelightLight::API_EFFECT_SMOOTH)
	  ,_transitionDuration(Yeelight::API_PARAM_DURATION.count())
	  ,_extraTimeDarkness(0)
	  ,_brightnessMin(0)
	  ,_isBrightnessSwitchOffMinimum(false)
	  ,_brightnessMax(100)
	  ,_brightnessFactor(1.0)
	  ,_waitTimeQuota(API_DEFAULT_QUOTA_WAIT_TIME)
	  ,_musicModeServerPort(-1)
{
	NetUtils::discoverMdnsServices(_activeDeviceType);
}

LedDevice* LedDeviceYeelight::construct(const QJsonObject &deviceConfig)
{
	return new LedDeviceYeelight(deviceConfig);
}

bool LedDeviceYeelight::init(const QJsonObject &deviceConfig)
{
	// Overwrite non supported/required features
	setRewriteTime(0);

	if (deviceConfig["rewriteTime"].toInt(0) > 0)
	{
		Info (_log, "Yeelights do not require rewrites. Refresh time is ignored.");
	}
	qCDebug(leddevice_config).noquote() << "deviceConfig:" << JsonUtils::toCompact(_devConfig);

	// Initialise sub-class
	if (!LedDevice::init(deviceConfig))
	{
		return false;
	}

	bool isInitOK = false;
	//Get device specific configuration

	if ( deviceConfig[ CONFIG_COLOR_MODEL ].isString() )
	{
		_outputColorModel = deviceConfig[ CONFIG_COLOR_MODEL ].toString(QString::number(MODEL_RGB)).toInt();
	}
	else
	{
		_outputColorModel = deviceConfig[ CONFIG_COLOR_MODEL ].toInt(MODEL_RGB);
	}

	if ( deviceConfig[ CONFIG_TRANS_EFFECT ].isString() )
	{
		_transitionEffect = static_cast<YeelightLight::API_EFFECT>( deviceConfig[ CONFIG_TRANS_EFFECT ].toString(QString::number(YeelightLight::API_EFFECT_SMOOTH)).toInt() );
	}
	else
	{
		_transitionEffect = static_cast<YeelightLight::API_EFFECT>( deviceConfig[ CONFIG_TRANS_EFFECT ].toInt(YeelightLight::API_EFFECT_SMOOTH) );
	}

	_transitionDuration = deviceConfig[ CONFIG_TRANS_TIME ].toInt(Yeelight::API_PARAM_DURATION.count());
	_extraTimeDarkness	= _devConfig[CONFIG_EXTRA_TIME_DARKNESS].toInt(0);

	_brightnessMin		= _devConfig[CONFIG_BRIGHTNESS_MIN].toInt(0);
	_isBrightnessSwitchOffMinimum = _devConfig[CONFIG_BRIGHTNESS_SWITCHOFF].toBool(true);
	_brightnessMax		= _devConfig[CONFIG_BRIGHTNESS_MAX].toInt(100);
	_brightnessFactor	= _devConfig[CONFIG_BRIGHTNESSFACTOR].toDouble(1.0);

	QString outputColorModel = _outputColorModel == MODEL_RGB ? "RGB": "HSV";
	QString transitionEffect = _transitionEffect == YeelightLight::API_EFFECT_SMOOTH ? Yeelight::API_PARAM_EFFECT_SMOOTH : Yeelight::API_PARAM_EFFECT_SUDDEN;

	Debug(_log, "colorModel        : %s", QSTRING_CSTR(outputColorModel));
	Debug(_log, "Transitioneffect  : %s", QSTRING_CSTR(transitionEffect));
	Debug(_log, "Transitionduration: %d", _transitionDuration);
	Debug(_log, "Extra time darkn. : %d", _extraTimeDarkness );

	Debug(_log, "Brightn. Min      : %d", _brightnessMin );
	Debug(_log, "Brightn. Min Off  : %d", _isBrightnessSwitchOffMinimum );
	Debug(_log, "Brightn. Max      : %d", _brightnessMax );
	Debug(_log, "Brightn. Factor   : %.2f", _brightnessFactor );

	_isRestoreOrigState     = _devConfig[CONFIG_RESTORE_STATE].toBool(false);
	Debug(_log, "RestoreOrigState  : %d", _isRestoreOrigState);

	_waitTimeQuota	= _devConfig[CONFIG_QUOTA_WAIT_TIME].toInt(0);
	Debug(_log, "Wait time (quota) : %d", _waitTimeQuota );

	QJsonArray configuredYeelightLights   = _devConfig[CONFIG_LIGHTS].toArray();
	int configuredYeelightsCount = 0;
	for (const QJsonValueRef light : configuredYeelightLights)
	{
		QString hostName = light.toObject().value(CONFIG_HOST).toString();
		int port = light.toObject().value(CONFIG_PORT).toInt(API_DEFAULT_PORT);

		if ( !hostName.isEmpty() )
		{
			QString name = light.toObject().value("name").toString();
			Debug(_log, "Light [%u] - %s (%s:%d)", configuredYeelightsCount, QSTRING_CSTR(name), QSTRING_CSTR(hostName), port );
			++configuredYeelightsCount;
		}
	}
	Debug(_log, "Light configured  : %d", configuredYeelightsCount );

	int configuredLedCount = this->getLedCount();
	if (configuredYeelightsCount < configuredLedCount )
	{
		QString errorReason = QString("Not enough Yeelights [%1] for configured LEDs [%2] found!")
									.arg(configuredYeelightsCount)
									.arg(configuredLedCount);
		this->setInError(errorReason);
		isInitOK = false;
	}
	else
	{

		if (  configuredYeelightsCount > configuredLedCount )
		{
			Warning(_log, "More Yeelights defined [%d] than configured LEDs [%d].", configuredYeelightsCount, configuredLedCount );
		}

		_lightsAddressList.clear();
		for (int j = 0; j < configuredLedCount ; ++j)
		{
			QString hostName = configuredYeelightLights[j].toObject().value(CONFIG_HOST).toString();
			int port = configuredYeelightLights[j].toObject().value(CONFIG_PORT).toInt(API_DEFAULT_PORT);
			_lightsAddressList.append( { hostName, port} );
		}

		if ( updateLights(_lightsAddressList) )
		{
			isInitOK = true;
		}
	}

	return isInitOK;
}

bool LedDeviceYeelight::startMusicModeServer()
{
	qCDebug(leddevice_flow) << "Starting MusicModeServer"
	                        << QString("enabled [%1], _isDeviceReady [%2]")
	                               .arg(_isEnabled)
	                               .arg(_isDeviceReady);

	if (_tcpMusicModeServer == nullptr)
	{
		_tcpMusicModeServer.reset(new QTcpServer());
	}

	if (!_tcpMusicModeServer->isListening())
	{
		if (!_tcpMusicModeServer->listen(QHostAddress::AnyIPv4))
		{
			const QString errorReason =
			    QString("Failed to start music mode server: (%1) %2")
			        .arg(_tcpMusicModeServer->serverError())
			        .arg(_tcpMusicModeServer->errorString());

			setInError(errorReason);
			return false;
		}
	}

	if (_isDeviceInError || !_tcpMusicModeServer->isListening())
	{
		return false;
	}

	_musicModeServerPort = _tcpMusicModeServer->serverPort();

	Debug(_log, "The music mode server is running on port %d",
	      _musicModeServerPort);

	return true;
}

bool LedDeviceYeelight::stopMusicModeServer()
{
	qCDebug(leddevice_flow) << "Stopping MusicModeServer" << QString("enabled [%1], _isDeviceReady [%2]").arg(_isEnabled).arg(_isDeviceReady);

	if ( _tcpMusicModeServer.isNull() )
	{
		return true;
	}

	if ( _tcpMusicModeServer->isListening() )
	{
		Debug(_log, "Stop MusicModeServer");
		_tcpMusicModeServer->close();
	}
	return true;
}

int LedDeviceYeelight::open()
{
	qCDebug(leddevice_flow) << "enabled [" << _isEnabled << "], _isDeviceReady [" << _isDeviceReady << "]";
	int retval = -1;
	_isDeviceReady = false;

	// Open/Start LedDevice based on configuration
	if ( !_lights.empty() )
	{
		if ( startMusicModeServer() )
		{
			int lightsInError = 0;
			for (auto& light : _lights)
			{
				light.setTransitionEffect( _transitionEffect, _transitionDuration );
				light.setBrightnessConfig( _brightnessMin, _brightnessMax, _isBrightnessSwitchOffMinimum, _extraTimeDarkness, _brightnessFactor );
				light.setQuotaWaitTime(_waitTimeQuota);

				if ( ! light.open() )
				{
					Error( _log, "Failed to open [%s]", QSTRING_CSTR(light.getName()) );
					++lightsInError;
				}
			}
			if ( lightsInError < static_cast<int>(_lights.size()) )
			{
				// Everything is OK -> enable device
				_isDeviceReady = true;
				retval = 0;
			}
			else
			{
				this->setInError( "All Yeelights failed to be opened!" );
			}
		}
	}
	else
	{
		// On error/exceptions, set LedDevice in error
	}

	qCDebug(leddevice_flow) << "retval [" << retval << "], enabled [" << _isEnabled << "], _isDeviceReady [" << _isDeviceReady << "]";
	return retval;
}

int LedDeviceYeelight::close()
{
	qCDebug(leddevice_flow) << "enabled [" << _isEnabled << "], _isDeviceReady [" << _isDeviceReady << "]";

	int retval = 0;
	_isDeviceReady = false;

    // Stop accepting new music mode connections
    stopMusicModeServer();

	// LedDevice specific closing activities
	//Close all Yeelight lights
	for (auto& light : _lights)
	{
		light.close();
	}

	qCDebug(leddevice_flow) << "retval [" << retval << "], enabled [" << _isEnabled << "], _isDeviceReady [" << _isDeviceReady << "]";
	return retval;
}

bool LedDeviceYeelight::updateLights(const QVector<yeelightAddress> &list)
{
	bool rc = false;
	qCDebug(leddevice_flow) << "enabled [" << _isEnabled << "], _isDeviceReady [" << _isDeviceReady << "]";
	if(!_lightsAddressList.empty())
	{
		// search user light-id inside map and create light if found
		_lights.clear();

		for(const auto& yeelightAddress : _lightsAddressList )
		{
			QString host = yeelightAddress.host;

			if ( list.contains(yeelightAddress) )
			{
				int port = yeelightAddress.port;

				Debug(_log,"Add Yeelight %s:%d", QSTRING_CSTR(host), port );
				_lights.append( YeelightLight(_log, host, static_cast<quint16>(port)));
			}
			else
			{
				Warning(_log,"Configured light-address %s is not available", QSTRING_CSTR(host) );
			}
		}
		setLightsCount ( static_cast<uint>( _lights.size() ));
		rc = true;
	}
	return rc;
}

bool LedDeviceYeelight::powerOn()
{
	if ( _isDeviceReady)
	{
		//Power-on all Yeelights
		for (auto& light : _lights)
		{
			if ( light.isReady() && !light.isInMusicMode() )
			{
				light.setPower(true, YeelightLight::API_EFFECT_SMOOTH, 5000);
			}
		}
	}
	return true;
}

bool LedDeviceYeelight::powerOff()
{
	if ( _isDeviceReady)
	{
		writeBlack();

		//Power-off all Yeelights
		for (auto& light : _lights)
		{
			light.setPower( false, _transitionEffect, Yeelight::API_PARAM_DURATION_POWERONOFF.count());
		}
	}
	return true;
}

bool LedDeviceYeelight::storeState()
{
	bool rc = true;

	for (auto& light : _lights)
	{
		light.storeState();
	}
	return rc;
}

bool LedDeviceYeelight::restoreState()
{
	bool rc = true;

	for (auto& light : _lights)
	{
		light.restoreState();
		if ( !light.wasOriginallyOn() )
		{
			light.setPower( false, _transitionEffect, Yeelight::API_PARAM_DURATION_POWERONOFF.count());
		}
	}
	return rc;
}

QJsonArray LedDeviceYeelight::discover()
{
	QJsonArray deviceList;

	SSDPDiscover discover;
	discover.setPort(SSDP_PORT);
	discover.skipDuplicateKeys(true);
	discover.setSearchFilter(SSDP_FILTER, SSDP_FILTER_HEADER);
	QString searchTarget = SSDP_ID;

	if ( discover.discoverServices(searchTarget) > 0 )
	{
		deviceList = discover.getServicesDiscoveredJson();
	}
	return deviceList;
}

QJsonObject LedDeviceYeelight::discover(const QJsonObject& /*params*/)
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
#else
	QString discoveryMethod("ssdp");
	deviceList = discover();
#endif

	devicesDiscovered.insert("discoveryMethod", discoveryMethod);
	devicesDiscovered.insert("devices", deviceList);

	return devicesDiscovered;
}

void LedDeviceYeelight::discoverAsync(const QJsonObject& /*params*/, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	QPointer<LedDeviceYeelight> self(this);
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
	ssdp->setPort(SSDP_PORT);
	ssdp->skipDuplicateKeys(true);
	ssdp->setSearchFilter(SSDP_FILTER, SSDP_FILTER_HEADER);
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

QJsonObject LedDeviceYeelight::getProperties(const QJsonObject& params)
{
	QJsonObject properties;

	QString hostName = params[CONFIG_HOST].toString("");
	auto apiPort =  params[CONFIG_PORT].toInt(API_DEFAULT_PORT);

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(hostName) );

	NetUtils::convertMdnsToIp(_log, hostName);
	YeelightLight yeelight(_log, hostName, static_cast<quint16>(apiPort));
	if ( yeelight.open() )
	{
		properties.insert("properties", yeelight.getProperties());
		yeelight.close();
	}

	return properties;
}

void LedDeviceYeelight::getPropertiesAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	QString const hostName = params[CONFIG_HOST].toString("");
	auto const apiPort = params[CONFIG_PORT].toInt(API_DEFAULT_PORT);

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(hostName));

	QPointer<LedDeviceYeelight> self(this);
	NetUtils::convertMdnsToIpAsync(_log, hostName, apiPort, QAbstractSocket::AnyIPProtocol, context,
		[self, apiPort, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int /*resolvedPort*/) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			QJsonObject properties;
			YeelightLight yeelight(self->_log, resolvedHost, static_cast<quint16>(apiPort));
			if (yeelight.open())
			{
				properties.insert("properties", yeelight.getProperties());
				yeelight.close();
			}
			callback(properties);
		});
}

void LedDeviceYeelight::identify(const QJsonObject& params)
{
	QString hostName = params[CONFIG_HOST].toString("");
	auto apiPort = params[CONFIG_PORT].toInt(API_DEFAULT_PORT);

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(hostName) );

	NetUtils::convertMdnsToIp(_log, hostName);
	YeelightLight yeelight(_log, hostName, static_cast<quint16>(apiPort));
	if ( yeelight.open() )
	{
		yeelight.identify();
		yeelight.close();
	}
}

void LedDeviceYeelight::identifyAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceVoidCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	QString const hostName = params[CONFIG_HOST].toString("");
	auto const apiPort = params[CONFIG_PORT].toInt(API_DEFAULT_PORT);

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(hostName));

	QPointer<LedDeviceYeelight> self(this);
	NetUtils::convertMdnsToIpAsync(_log, hostName, apiPort, QAbstractSocket::AnyIPProtocol, context,
		[self, apiPort, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int /*resolvedPort*/) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			YeelightLight yeelight(self->_log, resolvedHost, static_cast<quint16>(apiPort));
			if (yeelight.open())
			{
				yeelight.identify();
				yeelight.close();
			}
			callback();
		});
}

int LedDeviceYeelight::write(const QVector<ColorRgb> & ledValues)
{
	int rc = -1;

	//Update on all Yeelights by iterating through lights and set colors.
	unsigned int idx = 0;
	int lightsInError = 0;
	for (auto& light : _lights)
	{
		// Get color
		ColorRgb color = ledValues.at(idx);

		if ( light.isReady()  )
		{
			bool skipWrite = false;
			if ( !light.isInMusicMode() )
			{
				if (light.setMusicMode(true, _musicModeServerPort))
				{
					// Wait for callback of the device to establish streaming socket
					if ( _tcpMusicModeServer->waitForNewConnection(CONNECT_STREAM_TIMEOUT.count()) )
					{
						light.setStreamSocket( _tcpMusicModeServer->nextPendingConnection() );
					}
					else
					{
						QString errorReason = QString("(%1) %2").arg(_tcpMusicModeServer->serverError()).arg(_tcpMusicModeServer->errorString());
						if (_tcpMusicModeServer->serverError() == QAbstractSocket::TemporaryError)
						{
							Info(_log, "Ignore write Error [%s]: _tcpMusicModeServer: %s", QSTRING_CSTR(light.getName()), QSTRING_CSTR(errorReason));
							skipWrite = true;
						}
						else
						{
							Warning(_log, "write Error [%s]: _tcpMusicModeServer: %s", QSTRING_CSTR(light.getName()), QSTRING_CSTR(errorReason));
							light.setInError("Failed to get stream socket");
						}
				}
				}
				else
				{
					qCDebug(leddevice_control) << "setMusicMode failed due to command quota issue, skip write and try with next";
					skipWrite = true;
				}
			}

			if ( !skipWrite )
			{
				// Update light with given color
				if ( _outputColorModel == MODEL_RGB )
				{
					light.setColorRGB( color );
				}
				else
				{
					light.setColorHSV( color );
				}
			}
		}
		else
		{
			++lightsInError;
		}
		++idx;
	}

	if ( ! (lightsInError < static_cast<int>(_lights.size())) )
	{
		this->setInError( "All Yeelights in error - stopping device!" );
	}
	else
	{
		// Minimum one Yeelight device is working, continue updating devices
		rc = 0;
	}
	return rc;
}
