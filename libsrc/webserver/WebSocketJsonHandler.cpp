#include "WebSocketJsonHandler.h"

#include <api/JsonAPI.h>
#include <api/JsonCallbacks.h>
#include <utils/JsonUtils.h>
#include <netutils/NetOrigin.h>
#include <hyperion/AuthManager.h>

Q_LOGGING_CATEGORY(comm_websocket_track, "hyperion.comm.websocket.track");
Q_LOGGING_CATEGORY(comm_websocket_receive, "hyperion.comm.websocket.receive");
Q_LOGGING_CATEGORY(comm_websocket_send, "hyperion.comm.websocket.send");

WebSocketJsonHandler::WebSocketJsonHandler(QWebSocket* websocket, QObject* parent)
	: QObject(parent)
	, _websocket(websocket)
	, _log(Logger::getInstance("WEBSOCKET"))
{
	connect(_websocket, &QWebSocket::textMessageReceived, this, &WebSocketJsonHandler::onTextMessageReceived);
	connect(_websocket, &QWebSocket::binaryMessageReceived, this, &WebSocketJsonHandler::onBinaryMessageReceived);
	connect(_websocket, &QWebSocket::disconnected, this, &WebSocketJsonHandler::onDisconnected);

	_peerAddress = _websocket->peerAddress().toString();
	_origin = websocket->origin();
	qCDebug(comm_websocket_track) << "New WebSocket connection from" << _peerAddress << "initiated via:" << _origin;

	bool localConnection = false;
	if (auto origin = NetOrigin::getInstanceWeak().toStrongRef())
	{
		localConnection = origin->isLocalAddress(_websocket->peerAddress(), _websocket->localAddress());
	}

	// JSON processor
	_jsonAPI = MAKE_TRACKED_SHARED(JsonAPI, _peerAddress, _log, localConnection);

	connect(_jsonAPI.get(), &JsonAPI::callbackReady, this, &WebSocketJsonHandler::sendMessage);
	connect(_jsonAPI->getCallBack().get(), &JsonCallbacks::callbackReady, this, &WebSocketJsonHandler::sendMessage);

	// Init JsonAPI
	_jsonAPI->initialize();
}

void WebSocketJsonHandler::close()
{
	qCDebug(comm_websocket_track) << "[" << _peerAddress << "] WebSocket closing connection.";
	_websocket->close(QWebSocketProtocol::CloseCodeNormal, "Server closed connection");
}

void WebSocketJsonHandler::onTextMessageReceived(const QString& message)
{
	qCDebug(comm_websocket_receive) << "[" << _peerAddress << "] WebSocket message received:" << message;
	// Commands may run a nested event loop, i.e. the client can disconnect before the command returned.
	// QWebSocket does not support this while it emits a message, therefore the message is processed later.
	const bool wasEmpty = _pendingMessages.isEmpty();
	_pendingMessages.append(message);
	if (wasEmpty && !_isProcessing)
	{
		QMetaObject::invokeMethod(this, &WebSocketJsonHandler::processMessages, Qt::QueuedConnection);
	}
}

void WebSocketJsonHandler::processMessages()
{
	if (_isProcessing || _pendingMessages.isEmpty() || _jsonAPI.isNull())
	{
		return;
	}

	_isProcessing = true;
	emit commandStarted();
	while (!_pendingMessages.isEmpty())
	{
		_jsonAPI->handleMessage(_pendingMessages.takeFirst());
	}
	_isProcessing = false;
	emit commandFinished();
}

void WebSocketJsonHandler::onBinaryMessageReceived(const QByteArray& message)
{
	qCDebug(comm_websocket_receive) << "[" << _peerAddress << "] WebSocket message received:" << message.toHex();
	Warning(_log,"Unexpected binary message received");
}

qint64 WebSocketJsonHandler::sendMessage(QJsonObject obj)
{
	qCDebug(comm_websocket_send) << "[" << _peerAddress << "] WebSocket send message: " << obj;
	return _websocket->sendTextMessage(JsonUtils::jsonValueToQString(obj));
}

void WebSocketJsonHandler::onDisconnected()
{
	_pendingMessages.clear();
	Debug(_log, "WebSocket disconnected from %s initiated via: %s", QSTRING_CSTR(_peerAddress), QSTRING_CSTR(_origin));
}
