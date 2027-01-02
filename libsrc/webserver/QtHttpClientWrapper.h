#ifndef QTHTTPCLIENTWRAPPER_H
#define QTHTTPCLIENTWRAPPER_H

#include <QObject>
#include <QString>
#include <QWebSocketServer>
#include <QCoreApplication>
#include <QSharedPointer>
#include <QLoggingCategory>

#include "QtHttpReply.h"

Q_DECLARE_LOGGING_CATEGORY(comm_http_client_track);

class QTcpSocket;

class QtHttpRequest;
class QtHttpReply;
class QtHttpServer;
class WebSocketClient;
class WebSocketJsonHandler;
class WebJsonRpc;

class QtHttpClientWrapper : public QObject {
	Q_OBJECT

public:
	explicit QtHttpClientWrapper (QTcpSocket * sock, const bool& localConnection, QtHttpServer * parent);

	static const char SPACE = ' ';
	static const char COLON = ':';
	static const QByteArray & CRLF;

	enum ParsingStatus {
		ParsingError    = -1,
		AwaitingRequest =  0,
		AwaitingHeaders =  1,
		AwaitingContent =  2,
		RequestParsed   =  3
	};

	QString getGuid (void);
	/// @brief Wrapper for sendReplyToClient(), handles m_parsingStatus and signal connect
	void sendToClientWithReply (QtHttpReply * reply);

	///
	/// @brief close a connection with FORBIDDEN header (used from JsonAPI over HTTP)
	///
	void closeConnection(QtHttpReply::StatusCode code);

	void closeWebSocketConnection();

	/// @brief Mark that an API command is running for this connection.
	/// Commands may run a nested event loop, i.e. the client can disconnect before the command returned.
	void beginCommand();
	void endCommand();

	/// @brief Delete this object (and its socket), but not while a command is running.
	void deleteWhenIdle();

	bool isWebSocketConnectionOpen() const
	{
		return !m_websocketClient.isNull();
	}

	bool isSocketOwnedByWebSocketServer() const
	{
		return !m_websocketServer.isNull();
	}

signals:
	void newWebSocketConnection();
	void disconnected();

private slots:
	void onClientDataReceived (void);
	void onNewWebSocketConnection();

protected:
	ParsingStatus sendReplyToClient (QtHttpReply * reply);

protected slots:
	void onReplySendHeadersRequested (void);
	void onReplySendDataRequested    (void);

private:

	void injectCorsHeaders(QtHttpReply* reply) const;

	QString           m_guid;
	ParsingStatus     m_parsingStatus;
	QTcpSocket    *   m_sockClient;
	QtHttpRequest *   m_currentRequest;
	QtHttpServer  *   m_serverHandle;
	const bool        m_localConnection;
	int               m_runningCommands = 0;
	bool              m_isDeleteRequested = false;
	QByteArray        m_fragment;
	QSharedPointer<WebSocketJsonHandler> m_websocketClient;
	QSharedPointer<WebJsonRpc> m_webJsonRpc;
	QSharedPointer<QWebSocketServer> m_websocketServer;
};

#endif // QTHTTPCLIENTWRAPPER_H
