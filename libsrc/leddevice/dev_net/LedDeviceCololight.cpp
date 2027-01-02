#include "LedDeviceCololight.h"

#include <utils/QStringUtils.h>
#include <utils/WaitTime.h>
#include <QUdpSocket>
#include <QHostInfo>
#include <QtEndian>

#include <chrono>

// mDNS net utils
#include <mdns/MdnsNetUtils.h>

// Constants
namespace {
	// Configuration settings
	const char CONFIG_HOST[] = "host";
	const char CONFIG_HW_LED_COUNT[] = "hardwareLedCount";

	const int COLOLIGHT_BEADS_PER_MODULE = 19;

	const int STREAM_DEFAULT_PORT = 8900;

	// Cololight discovery service
	const char DISCOVERY_ADDRESS[] = "255.255.255.255";
	const quint16 DISCOVERY_PORT = 12345;
	const char DISCOVERY_MESSAGE[] = "Z-SEARCH * \r\n";
	constexpr std::chrono::milliseconds DEFAULT_DISCOVERY_TIMEOUT{ 2000 };
	constexpr std::chrono::milliseconds DEFAULT_READ_TIMEOUT{ 1000 };
	constexpr std::chrono::milliseconds DEFAULT_IDENTIFY_TIME{ 2000 };

	const char COLOLIGHT_MODEL[] = "mod";
	const char COLOLIGHT_MODEL_TYPE[] = "subkey";
	const char COLOLIGHT_MAC[] = "sn";
	const char COLOLIGHT_NAME[] = "name";

	const char COLOLIGHT_MODEL_IDENTIFIER[] = "OD_WE_QUAN";
} //End of constants

LedDeviceCololight::LedDeviceCololight(const QJsonObject& deviceConfig)
	: ProviderUdp(deviceConfig)
	, _modelType(-1)
	, _ledLayoutType(-1)
	, _ledBeadCount(0)
	, _distance(0)
	, _sequenceNumber(1)
{
	NetUtils::discoverMdnsServices(_activeDeviceType);

	_packetFixPart.append(reinterpret_cast<const char*>(PACKET_HEADER), sizeof(PACKET_HEADER));
	_packetFixPart.append(reinterpret_cast<const char*>(PACKET_SECU), sizeof(PACKET_SECU));
}

LedDevice* LedDeviceCololight::construct(const QJsonObject& deviceConfig)
{
	return new LedDeviceCololight(deviceConfig);
}

bool LedDeviceCololight::init(const QJsonObject& deviceConfig)
{
	bool isInitOK {false};

	if ( ProviderUdp::init(deviceConfig) )
	{
		_hostName = _devConfig[ CONFIG_HOST ].toString();
		_port = STREAM_DEFAULT_PORT;
		isInitOK = true;
	}
	return isInitOK;
}

bool LedDeviceCololight::initLedsConfiguration()
{
	if (!getInfo())
	{
		QString errorReason = QString("Cololight device (%1) not accessible to get additional properties!")
								  .arg(getHostName());
		setInError(errorReason);
		return false;
	}

	QString modelTypeText;

	switch (_modelType) {
	case STRIP:
		modelTypeText = "Strip";
		_ledLayoutType = STRIP_LAYOUT;
		break;
	case PLUS:
		_ledLayoutType = MODLUE_LAYOUT;
		modelTypeText = "Plus";
		break;
	default:
		_modelType = STRIP;
		modelTypeText = "Strip";
		_ledLayoutType = STRIP_LAYOUT;
		Info(_log, "Model not identified, assuming Cololight %s", QSTRING_CSTR(modelTypeText));
		break;
	}
	Debug(_log, "Model type   : %s", QSTRING_CSTR(modelTypeText));

	if (getLedCount() == 0)
	{
		setLedCount(_devConfig[CONFIG_HW_LED_COUNT].toInt(0));
	}

	Debug(_log, "LedCount     : %d", getLedCount());

	int configuredLedCount = _devConfig["currentLedCount"].toInt(1);

	if (getLedCount() < configuredLedCount)
	{
		QString errorReason = QString("Not enough LEDs [%1] for configured LEDs in layout [%2] found!")
									.arg(getLedCount())
									.arg(configuredLedCount);
		this->setInError(errorReason);
		return false;
	}

	if (getLedCount() > configuredLedCount)
	{
		Info(_log, "%s: More LEDs [%d] than configured LEDs in layout [%d].", QSTRING_CSTR(this->getActiveDeviceType()), getLedCount(), configuredLedCount);
	}

	return true;
}

void LedDeviceCololight::initDirectColorCmdTemplate()
{
	int ledNumber = this->getLedCount();

	_directColorCommandTemplate.clear();

	//Packet
	_directColorCommandTemplate.append(static_cast<char>(bufferMode::LIGHTBEAD)); // idx

	int beads = 1;
	if (_ledLayoutType == MODLUE_LAYOUT)
	{
		beads = COLOLIGHT_BEADS_PER_MODULE;
	}

	for (int i = 0; i < ledNumber; ++i)
	{
		_directColorCommandTemplate.append(static_cast<char>(i * beads + 1));
		_directColorCommandTemplate.append(static_cast<char>(i * beads + beads));
		_directColorCommandTemplate.append(3, static_cast<char>(0x00));
	}
}

int LedDeviceCololight::open()
{
	_isDeviceReady = false;
	this->setIsRecoverable(true);

	if (_hostName.isNull())
	{
		Error(_log, "Empty hostname or IP address. UDP stream cannot be initiatised.");
		return -1;
	}

	NetUtils::convertMdnsToIp(_log, _hostName);
	if (ProviderUdp::open() == 0)
	{
		initDirectColorCmdTemplate();

		// Everything is OK, device is ready
		_isDeviceReady = true;
	}

	return _isDeviceReady ? 0 : -1;
}

bool LedDeviceCololight::getInfo()
{
	QByteArray command;

	const quint8 packetSize = 2;
	int  fixPartsize = sizeof(TL1_CMD_FIXED_PART);

	command.resize(sizeof(TL1_CMD_FIXED_PART) + packetSize);
	command.fill('\0');

	command[fixPartsize - 3] = static_cast<char>(SETVAR); // verb
	command[fixPartsize - 2] = static_cast<char>(_sequenceNumber); // ctag
	command[fixPartsize - 1] = static_cast<char>(packetSize); // length

	//Packet
	command[fixPartsize] = static_cast<char>(READ_INFO_FROM_STORAGE); // idx
	command[fixPartsize + 1] = static_cast<char>(0x01); // idx

	if (!sendRequest(TL1_CMD, command))
	{
		return false;
	}
	QByteArray response;
	if (!readResponse(response))
	{
		return false;
	}

	qCDebug(leddevice_properties) << QString("#[0x%1], Data returned: [%2]").arg(QString::number(_sequenceNumber, 16), response.toHex());

	quint16 ledNum = qFromBigEndian<quint16>(response.data() + 1);

	if (ledNum == 0xFFFF)
	{
		_modelType = -1;
		_ledLayoutType = -1;
		_distance = 0;
		setLedCount(0);

		Error(_log, "Number of LEDs cannot be resolved");
		return false;
	}

	_ledBeadCount = ledNum;
	// Cololight types are not identifyable currently
	// Work under the assumption that modules (Cololight Plus) have a number of beads and a Colologht Strip does not have a multiple of beads
	// The assumption will not hold true, if a user cuts the Strip to a multiple of beads...
	if (ledNum % COLOLIGHT_BEADS_PER_MODULE == 0)
	{
		_modelType = PLUS;
		_ledLayoutType = MODLUE_LAYOUT;
		_distance = ledNum / COLOLIGHT_BEADS_PER_MODULE;
		setLedCount(_distance);
	}
	else
	{
		_modelType = STRIP;
		_ledLayoutType = STRIP_LAYOUT;
		_distance = 0;
		setLedCount(ledNum);
	}

	Debug(_log, "#LEDs found [0x%x], [%u], distance [%d]", _ledBeadCount, _ledBeadCount, _distance);

	return true;
}

bool LedDeviceCololight::setEffect(const effect effect)
{
	return setColor(static_cast<uint32_t>(effect));
}

bool LedDeviceCololight::setColor(const ColorRgb colorRgb)
{
	uint32_t color = colorRgb.blue | (colorRgb.green << 8) | (colorRgb.red << 16) | (0x00 << 24);

	return setColor(color);
}

bool LedDeviceCololight::setColor(const uint32_t color)
{
	bool isCmdOK = false;

	QByteArray command;

	const quint8 packetSize = 6;
	int  fixPartsize = sizeof(TL1_CMD_FIXED_PART);

	command.resize(sizeof(TL1_CMD_FIXED_PART) + packetSize);
	command.fill('\0');

	command[fixPartsize - 3] = static_cast<char>(SET); // verb
	command[fixPartsize - 2] = static_cast<char>(_sequenceNumber); // ctag
	command[fixPartsize - 1] = static_cast<char>(packetSize); // length

	//Packet
	command[fixPartsize] = static_cast<char>(0x02); // idx
	command[fixPartsize + 1] = static_cast<char>(0xff); // set color or dynamic effect

	qToBigEndian<quint32>(color, command.data() + fixPartsize + 2);

	if (sendRequest(TL1_CMD, command))
	{
		QByteArray response;
		if (readResponse(response))
		{
			qCDebug(leddevice_control) << QString("#[0x%1], Data returned: [%2]").arg(QString::number(_sequenceNumber, 16), response.toHex());
			isCmdOK = true;
		}
	}

	return isCmdOK;
}

bool LedDeviceCololight::setState(bool isOn)
{
	bool isCmdOK = false;

	quint8 type = isOn ? STATE_ON : STATE_OFF;

	QByteArray command;

	const quint8 packetSize = 3;
	int  fixPartsize = sizeof(TL1_CMD_FIXED_PART);

	command.resize(sizeof(TL1_CMD_FIXED_PART) + packetSize);
	command.fill('\0');

	command[fixPartsize - 3] = static_cast<char>(SET); // verb
	command[fixPartsize - 2] = static_cast<char>(_sequenceNumber); // ctag
	command[fixPartsize - 1] = static_cast<char>(packetSize); // length

	//Packet
	command[fixPartsize] = static_cast<char>(BRIGTHNESS_CONTROL); // idx
	command[fixPartsize + 1] = static_cast<char>(type);	// type
	command[fixPartsize + 2] = static_cast<char>(isOn);	// value

	if (sendRequest(TL1_CMD, command))
	{
		QByteArray response;
		if (readResponse(response))
		{
			qCDebug(leddevice_control) << QString("#[0x%1], Data returned: [%2]").arg(QString::number(_sequenceNumber, 16), response.toHex());
			isCmdOK = true;
		}
	}

	return isCmdOK;
}

bool LedDeviceCololight::setStateDirect(bool isOn)
{
	bool isCmdOK = false;

	QByteArray command;

	//Packet
	command.append(static_cast<char>(0x04)); // idx
	command.append(static_cast<char>(isOn)); // idx
	command.append(static_cast<char>(0xd7)); // idx

	if (sendRequest(DIRECT_CONTROL, command))
	{
		QByteArray response;
		if (readResponse(response))
		{
			qCDebug(leddevice_control) << QString("#[0x%1], Data returned: [%2]").arg(QString::number(_sequenceNumber, 16), response.toHex());
			isCmdOK = true;
		}
	}

	return isCmdOK;
}

bool LedDeviceCololight::setColor(const QVector<ColorRgb>& ledValues)
{
	auto ledNumber = ledValues.size();

	QByteArray command = _directColorCommandTemplate;

	//Update LED values, start from offset (mode + first start/stop pair) = 3
	for (int i = 0; i < ledNumber; ++i)
	{
		command[3 + i * 5] = static_cast<char>(ledValues[i].red);
		command[3 + i * 5 + 1] = static_cast<char>(ledValues[i].green);
		command[3 + i * 5 + 2] = static_cast<char>(ledValues[i].blue);
	}

	bool isCmdOK = sendRequest(DIRECT_CONTROL, command);

	return isCmdOK;
}

bool LedDeviceCololight::setTL1CommandMode(bool isOn)
{
	bool isCmdOK = false;

	quint8 type = isOn ? STATE_ON : STATE_OFF;

	QByteArray command;

	const quint8 packetSize = 2;
	int  fixPartsize = sizeof(TL1_CMD_FIXED_PART);

	command.resize(sizeof(TL1_CMD_FIXED_PART) + packetSize);
	command.fill('\0');

	command[fixPartsize - 3] = static_cast<char>(SETEEPROM); // verb
	command[fixPartsize - 2] = static_cast<char>(_sequenceNumber); // ctag
	command[fixPartsize - 1] = static_cast<char>(packetSize); // length

	//Packet
	command[fixPartsize] = static_cast<char>(COLOR_CONTROL); // idx
	command[fixPartsize + 1] = static_cast<char>(type);	// type

	if (sendRequest(TL1_CMD, command))
	{
		QByteArray response;
		if (readResponse(response))
		{
			qCDebug(leddevice_control) << QString("#[0x%1], Data returned: [%2]").arg(QString::number(_sequenceNumber, 16), response.toHex());
			isCmdOK = true;
		}
	}

	return isCmdOK;
}

bool LedDeviceCololight::sendRequest(const appID appID, const QByteArray& command)
{
	bool isSendOK = true;
	QByteArray packet(_packetFixPart);
	packet.append(static_cast<char>(_sequenceNumber));
	packet.append(command);

	auto size = static_cast<quint32>(static_cast<int>(sizeof(PACKET_SECU)) + 1 + command.size());

	qToBigEndian<quint16>(appID, packet.data() + 4);
	qToBigEndian<quint32>(size, packet.data() + 6);

	++_sequenceNumber;

	qCDebug(leddevice_write) << QString("packet: ([0x%1], [%2])[%3]").arg(QString::number(size, 16), QString::number(size), packet.toHex());

	if (writeBytes(packet) < 0)
	{
		isSendOK = false;
	}

	return isSendOK;
}

bool LedDeviceCololight::readResponse()
{
	QByteArray response;
	return readResponse(response);
}

bool LedDeviceCololight::readResponse(QByteArray& response)
{
	bool isRequestOK = false;
	if (_udpSocket->waitForReadyRead(DEFAULT_READ_TIMEOUT.count()))
	{
		while (_udpSocket->waitForReadyRead(200))
		{
			QByteArray datagram;

			while (_udpSocket->hasPendingDatagrams())
			{
				datagram.resize(static_cast<int>(_udpSocket->pendingDatagramSize()));
				QHostAddress senderIP;
				quint16 senderPort;

				_udpSocket->readDatagram(datagram.data(), datagram.size(), &senderIP, &senderPort);

				if (datagram.size() < 10)
				{
					continue;
				}

				qCDebug(leddevice_write) << "response: " << toHex(datagram, 64);

				quint16 appID = qFromBigEndian<quint16>(datagram.mid(4, sizeof(appID)));

				if (leddevice_write().isDebugEnabled() && appID == 0x8000)
				{
					QString tagVersion = datagram.left(2);
					quint32 packetSize = qFromBigEndian<quint32>(datagram.mid(sizeof(PACKET_HEADER) - sizeof(packetSize)));
					qCDebug(leddevice_write) << "Response HEADER: tagVersion [" << tagVersion << "], appID: [0x" << QString::number(appID, 16) << "][" << appID << "], packet size: [0x" << QString::number(packetSize, 16) << "][" << packetSize << "]";

					quint32 dictionary = qFromBigEndian<quint32>(datagram.mid(sizeof(PACKET_HEADER)));
					quint32 checkSum = qFromBigEndian<quint32>(datagram.mid(sizeof(PACKET_HEADER) + sizeof(dictionary)));
					quint32 salt = qFromBigEndian<quint32>(datagram.mid(sizeof(PACKET_HEADER) + sizeof(dictionary) + sizeof(checkSum), sizeof(salt)));
					quint32 sequenceNumber = qFromBigEndian<quint32>(datagram.mid(sizeof(PACKET_HEADER) + sizeof(dictionary) + sizeof(checkSum) + sizeof(salt)));
					qCDebug(leddevice_write) << "Response SECU  : Dict: [0x" << QString::number(dictionary, 16) << "][" << dictionary << "], Sum: [0x" << QString::number(checkSum, 16) << "][" << checkSum << "], Salt: [0x" << QString::number(salt, 16) << "][" << salt << "], SN: [0x" << QString::number(sequenceNumber, 16) << "][" << sequenceNumber << "]";

					auto packetSN = static_cast<quint8>(datagram.at(sizeof(PACKET_HEADER) + sizeof(PACKET_SECU)));
					qCDebug(leddevice_write) << "Response packSN: [0x" << QString::number(packetSN, 16) << "][" << packetSN << "]";
				}

				auto errorCode = static_cast<quint8>(datagram.at(sizeof(PACKET_HEADER) + sizeof(PACKET_SECU) + 1));

				int dataPartStart = sizeof(PACKET_HEADER) + sizeof(PACKET_SECU) + sizeof(TL1_CMD_FIXED_PART);

				if (errorCode != 0)
				{
					auto originalVerb = static_cast<quint8>(datagram.at(dataPartStart - 2) - 0x80);
					auto originalRequestPacketSN = static_cast<quint8>(datagram.at(dataPartStart - 1));

					if (errorCode == 16)
					{
						//TL1 Command failure
						Error(_log, "Request [0x%x] failed =with error [%u], appID [%u], originalVerb [0x%x]", originalRequestPacketSN, errorCode, appID, originalVerb);
					}
					else
					{
						Error(_log, "Request [0x%x] failed with error [%u], appID [%u]", originalRequestPacketSN, errorCode, appID);
					}
				}
				else
				{
					// TL1 Protocol
					if (appID == 0x8000)
					{
						if (dataPartStart < datagram.size())
						{
							auto dataLength = static_cast<quint8>(datagram.at(dataPartStart));

							response = datagram.mid(dataPartStart + 1, dataLength);
							if (leddevice_write().isDebugEnabled())
							{
								auto originalVerb = static_cast<quint8>(datagram.at(dataPartStart - 2) - 0x80);
								qCDebug(leddevice_write) << "Cmd [0x" << QString::number(originalVerb, 16) << "], Data returned: [" << toHex(response) << "]";
							}
						}
						else
						{
							qCDebug(leddevice_write) << "No additional data returned";
						}
					}
					isRequestOK = true;
				}
			}
		}
	}
	return isRequestOK;
}

int LedDeviceCololight::write(const QVector<ColorRgb>& ledValues)
{
	int rc = -1;

	if (setColor(ledValues))
	{
		rc = 0;
	}

	return rc;
}

bool LedDeviceCololight::powerOn()
{
	if ( !_isDeviceReady)
	{
		return false;
	}

	return setState(false) && setTL1CommandMode(false);
}

bool LedDeviceCololight::powerOff()
{
	if ( !_isDeviceReady)
	{
		return false;
	}

	writeBlack();
	bool isOff = setStateDirect(false);
	setTL1CommandMode(false);
	return isOff;
}

QJsonArray LedDeviceCololight::discover()
{
	QUdpSocket udpSocket;

	udpSocket.writeDatagram(QString(DISCOVERY_MESSAGE).toUtf8(), QHostAddress(DISCOVERY_ADDRESS), DISCOVERY_PORT);

	if (udpSocket.waitForReadyRead(DEFAULT_DISCOVERY_TIMEOUT.count()))
	{
		while (udpSocket.waitForReadyRead(200))
		{
			QByteArray datagram;

			while (udpSocket.hasPendingDatagrams())
			{
				datagram.resize(static_cast<int>(udpSocket.pendingDatagramSize()));
				QHostAddress senderIP;
				quint16 senderPort;

				udpSocket.readDatagram(datagram.data(), datagram.size(), &senderIP, &senderPort);

				QString data(datagram);

				QMap<QString, QString> headers;
				// parse request
				QStringList entries = QStringUtils::split(data, "\n", QStringUtils::SplitBehavior::SkipEmptyParts);
				for (auto entry : entries)
				{
					// split into key=value, be aware that value field may contain also a "="
					entry = entry.simplified();
					auto pos = entry.indexOf("=");
					if (pos == -1)
					{
						continue;
					}

					const QString key = entry.left(pos).trimmed().toLower();
					const QString value = entry.mid(pos + 1).trimmed();
					headers[key] = value;
				}

				if (headers.value("mod") == COLOLIGHT_MODEL_IDENTIFIER)
				{
					QString ipAddress = QHostAddress(senderIP.toIPv4Address()).toString();
					_services.insert(ipAddress, headers);

					Debug(_log, "Cololight discovered at [%s]", QSTRING_CSTR(ipAddress));
				}
			}
		}
	}

	QJsonArray deviceList;
	for (auto i = _services.begin(); i != _services.end(); ++i)
	{
		QJsonObject obj;

		const QString& ipAddress = i.key();
		obj.insert("ip", ipAddress);
		obj.insert("model", i.value().value(COLOLIGHT_MODEL));
		obj.insert("type", i.value().value(COLOLIGHT_MODEL_TYPE));
		obj.insert("mac", i.value().value(COLOLIGHT_MAC));
		obj.insert("name", i.value().value(COLOLIGHT_NAME));

		QHostInfo hostInfo = QHostInfo::fromName(i.key());
		if (hostInfo.error() == QHostInfo::NoError)
		{
			QString hostname = hostInfo.hostName();
			if (!QHostInfo::localDomainName().isEmpty())
			{
				obj.insert("hostname", hostname.remove("." + QHostInfo::localDomainName()));
				obj.insert("domain", QHostInfo::localDomainName());
			}
			else
			{
				if (hostname.startsWith(ipAddress))
				{
					obj.insert("hostname", ipAddress);

					QString domain = hostname.remove(ipAddress);
					if (domain.at(0) == '.')
					{
						domain.remove(0, 1);
					}
					obj.insert("domain", domain);
				}
				else
				{
					auto domainPos = hostname.indexOf('.');
					obj.insert("hostname", hostname.left(domainPos));
					obj.insert("domain", hostname.mid(domainPos + 1));
				}
			}
		}

		deviceList << obj;
	}
	return deviceList;
}

QJsonObject LedDeviceCololight::discover(const QJsonObject& /*params*/)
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

void LedDeviceCololight::discoverAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

#ifdef ENABLE_MDNS
	QPointer<LedDeviceCololight> self(this);
	QString const activeDeviceType = _activeDeviceType;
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
	callback(discover(params));
#endif
}

QJsonObject LedDeviceCololight::getProperties(const QJsonObject& params)
{
	_hostName = params[CONFIG_HOST].toString("");
	_port = STREAM_DEFAULT_PORT;

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName) );

	NetUtils::convertMdnsToIp(_log, _hostName);
	if (ProviderUdp::open() != 0)
	{
		return {};
	}

	QJsonObject properties;
	QJsonObject propertiesDetails;

	if (getInfo())
	{
		QString modelTypeText;

		switch (_modelType) {
		case STRIP:
			modelTypeText = "Strip";
			break;
		case PLUS:
			modelTypeText = "Plus";
			break;
		default:
			modelTypeText = "Strip";
			break;
		}
		propertiesDetails.insert("modelType", modelTypeText);
		propertiesDetails.insert("ledCount", getLedCount());
		propertiesDetails.insert("ledBeadCount", _ledBeadCount);
		propertiesDetails.insert("distance", _distance);
	}

	properties.insert("properties", propertiesDetails);

	return properties;
}

void LedDeviceCololight::getPropertiesAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	_hostName = params[CONFIG_HOST].toString("");
	_port = STREAM_DEFAULT_PORT;

	Info(_log, "Get properties for %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	QPointer<LedDeviceCololight> self(this);
	NetUtils::convertMdnsToIpAsync(_log, _hostName, _port, QAbstractSocket::AnyIPProtocol, context,
		[self, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int /*port*/) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			self->_hostName = resolvedHost;
			if (self->ProviderUdp::open() != 0)
			{
				callback({});
				return;
			}

			QJsonObject properties;
			QJsonObject propertiesDetails;

			if (self->getInfo())
			{
				QString modelTypeText;
				switch (self->_modelType) {
				case STRIP:
					modelTypeText = "Strip";
					break;
				case PLUS:
					modelTypeText = "Plus";
					break;
				default:
					modelTypeText = "Strip";
					break;
				}
				propertiesDetails.insert("modelType", modelTypeText);
				propertiesDetails.insert("ledCount", self->getLedCount());
				propertiesDetails.insert("ledBeadCount", self->_ledBeadCount);
				propertiesDetails.insert("distance", self->_distance);
			}

			properties.insert("properties", propertiesDetails);
			callback(properties);
		});
}

void LedDeviceCololight::identify(const QJsonObject& params)
{
	_hostName = params[CONFIG_HOST].toString("");
	_port = STREAM_DEFAULT_PORT;

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName) );

	NetUtils::convertMdnsToIp(_log, _hostName);
	if (ProviderUdp::open() != 0)
	{
		return;
	}

	if (setStateDirect(false) && setState(true))
	{
		setEffect(THE_CIRCUS);

		wait(DEFAULT_IDENTIFY_TIME);

		setColor(ColorRgb::BLACK);
	}
}

void LedDeviceCololight::identifyAsync(const QJsonObject& params, const QPointer<QObject>& context, LedDeviceVoidCallback callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	_hostName = params[CONFIG_HOST].toString("");
	_port = STREAM_DEFAULT_PORT;

	Info(_log, "Identify %s, hostname (%s)", QSTRING_CSTR(_activeDeviceType), QSTRING_CSTR(_hostName));

	QPointer<LedDeviceCololight> self(this);
	NetUtils::convertMdnsToIpAsync(_log, _hostName, _port, QAbstractSocket::AnyIPProtocol, context,
		[self, context, callback = std::move(callback)](bool /*ok*/, const QString& resolvedHost, int /*port*/) {
			if (self.isNull() || context.isNull())
			{
				return;
			}
			self->_hostName = resolvedHost;
			if (self->ProviderUdp::open() != 0)
			{
				callback();
				return;
			}

			if (self->setStateDirect(false) && self->setState(true))
			{
				self->setEffect(THE_CIRCUS);
				QTimer::singleShot(DEFAULT_IDENTIFY_TIME, context.data(), [self, context, callback]() {
					if (self.isNull() || context.isNull())
					{
						return;
					}
					self->setColor(ColorRgb::BLACK);
					callback();
				});
			}
			else
			{
				callback();
			}
		});
}
