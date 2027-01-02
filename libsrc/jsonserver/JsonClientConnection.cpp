// project includes
#include "JsonClientConnection.h"
#include <api/JsonAPI.h>
#include <api/JsonCallbacks.h>

// qt inc
Q_LOGGING_CATEGORY(comm_tcpsocket_track, "hyperion.comm.tcpsocket.track");
Q_LOGGING_CATEGORY(comm_tcpsocket_receive, "hyperion.comm.tcpsocket.receive");
Q_LOGGING_CATEGORY(comm_tcpsocket_send, "hyperion.comm.tcpsocket.send");

JsonClientConnection::JsonClientConnection(QTcpSocket* socket, bool localConnection)
    : QObject()
    , _socket(socket)
    , _log(Logger::getInstance("JSONCLIENTCONNECTION"))
    , _receiveBuffer()	
{
	TRACK_SCOPE();
	connect(_socket, &QTcpSocket::disconnected, this, &JsonClientConnection::disconnected);
	connect(_socket, &QTcpSocket::readyRead, this, &JsonClientConnection::readRequest);

	_peerAddress = getClientAddress().toString();

	qCDebug(comm_tcpsocket_track) << "New JSON TCP-Socket connection from" << _peerAddress;

	// create a new instance of JsonAPI
	_jsonAPI = MAKE_TRACKED_SHARED(JsonAPI, _peerAddress, _log, localConnection, false);
	// get the callback messages from JsonAPI and send it to the client
	connect(_jsonAPI.get(), &JsonAPI::callbackReady, this, &JsonClientConnection::sendMessage);

	connect(_jsonAPI->getCallBack().get(), &JsonCallbacks::callbackReady, this, &JsonClientConnection::sendMessage);

	_jsonAPI->initialize();
}

JsonClientConnection::~JsonClientConnection()
{
	TRACK_SCOPE();	
	if (_socket)
	{
		_socket->disconnectFromHost();
		_socket->deleteLater();
	}
}

void JsonClientConnection::readRequest()
{
	_receiveBuffer += _socket->readAll();
	// raw socket data, handling as usual
	auto bytes = _receiveBuffer.indexOf('\n') + 1;
	while(bytes > 0)
	{
		// create message string
		QString message(QByteArray(_receiveBuffer.data(), bytes));
		qCDebug(comm_tcpsocket_receive) << "[" << _peerAddress << "] TCP-Socket message received:" << message;

		// remove message data from buffer
		_receiveBuffer = _receiveBuffer.mid(bytes);

		// handle message
		++_runningCommands;
		_jsonAPI->handleMessage(message);
		--_runningCommands;

		if (_isDeleteRequested)
		{
			if (_runningCommands == 0)
			{
				deleteLater();
			}
			return;
		}

		// try too look up '\n' again
		bytes = _receiveBuffer.indexOf('\n') + 1;
	}
}

void JsonClientConnection::deleteWhenIdle()
{
	_isDeleteRequested = true;
	if (_runningCommands == 0)
	{
		deleteLater();
	}
}

qint64 JsonClientConnection::sendMessage(QJsonObject message)
{
	if (!_socket || (_socket->state() != QAbstractSocket::ConnectedState))
	{
		return 0;
	}

	qCDebug(comm_tcpsocket_send) << "[" << _peerAddress << "] JSON TCP-Socket send message: " << message;
	QJsonDocument writer(message);
	QByteArray data = writer.toJson(QJsonDocument::Compact);
	data.append('\n');

	return _socket->write(data.data(), data.size());
}

void JsonClientConnection::disconnected()
{
	qCDebug(comm_tcpsocket_track) << "JSON TCP-Socket disconnects from" << _peerAddress;
	emit connectionClosed();
}

QHostAddress JsonClientConnection::getClientAddress() const
{
	return _socket->peerAddress();
}
