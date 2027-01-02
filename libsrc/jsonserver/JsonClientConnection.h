#pragma once

// Qt includes
#include <QString>
#include <QByteArray>
#include <QJsonObject>
#include <QHostAddress>
#include <QTcpSocket>
#include <QLoggingCategory>

// util includes
#include <utils/Logger.h>

Q_DECLARE_LOGGING_CATEGORY(comm_tcpsocket_track);
Q_DECLARE_LOGGING_CATEGORY(comm_tcpsocket_send);
Q_DECLARE_LOGGING_CATEGORY(comm_tcpsocket_receive);

class JsonAPI;
class QTcpSocket;

///
/// The JSON TCP-Socket Connection object created by \a JsonServer when a new connection is established
///
class JsonClientConnection : public QObject
{
	Q_OBJECT

public:
	///
	/// Constructor
	/// @param socket The Socket object for this connection
	///
	JsonClientConnection(QTcpSocket * socket, bool localConnection);
	~JsonClientConnection() override;

	QHostAddress getClientAddress() const;

	/// @brief Delete this object, but not while a command is running.
	/// Commands may run a nested event loop, i.e. the client can disconnect before the command returned.
	void deleteWhenIdle();

signals:
	void connectionClosed();

public slots:
	qint64 sendMessage(QJsonObject);

private slots:
	///
	/// Slot called when new data has arrived
	///
	void readRequest();
	void disconnected();

private:
	QTcpSocket* _socket;
	int _runningCommands = 0;
	bool _isDeleteRequested = false;
	
	QSharedPointer<Logger> _log;
	QSharedPointer<JsonAPI> _jsonAPI;
	QString _peerAddress;

	/// The buffer used for reading data from the socket
	QByteArray _receiveBuffer;
};
