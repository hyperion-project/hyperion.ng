#pragma once

#include <QTcpServer>
#include <QUrl>
#include <QHostAddress>
#include <QHostInfo>
#include <QThread>
#include <QEventLoop>
#include <QTimer>
#include <QJsonArray>
#include <utility>

#include <HyperionConfig.h>
#include <utils/Logger.h>

#include <utils/MdnsUtils.h>
#ifdef ENABLE_MDNS
#include <mdns/MdnsBrowser.h>
#include <mdns/MdnsServiceRegister.h>
#endif

namespace NetUtils {

const int MAX_PORT = 65535;

///
/// @brief Check if the port is available for listening
/// @param[in/out] port  The port to test, will be incremented if port is in use
/// @param         log   The logger of the caller to print
/// @return        True on success else false
///
inline bool portAvailable(quint16& port, QSharedPointer<Logger> log)
{
	const quint16 prevPort = port;
	QTcpServer server;
	int failCount = 0;

	while (!server.listen(QHostAddress::Any, port))
	{
		++failCount;
		QAbstractSocket::SocketError err = server.serverError();
		QString errString = server.errorString();

		if (failCount == 1)
		{
			Warning(log, "Port '%d' binding failed. SocketError: %d (%s)",
					port, err, QSTRING_CSTR(errString));
		}
		else
		{
			Debug(log, "Port '%d' binding failed. SocketError: %d (%s)",
				  port, err, QSTRING_CSTR(errString));
		}

		// UnsupportedSocketOperationError typically means a system proxy rejected the
		// bind (SOCKSv5 does not support listen). Aborting immediately if it occurs — no port will succeed.
		if (err == QAbstractSocket::UnsupportedSocketOperationError)
		{
			Error(log, "Port '%d' bind rejected as unsupported operation (proxy?). Aborting port search.", port);
			return false;
		}

		// On some platforms (notably Windows), certain ports fail with SocketAccessError
		// due to OS/proxy reservations or exclusions while higher ports remain available.
		if (err == QAbstractSocket::SocketAccessError)
		{
			Debug(log, "Port '%d' is reserved or excluded by the OS/Proxy, trying next port.", port);
		}

		if (port >= MAX_PORT)
		{
			Error(log, "Reached maximum port limit (%d).", MAX_PORT);
			return false;
		}

		port++;
	}

	// Explicitly release the port now that we proved we could listen on it.
	server.close();

	if (port != prevPort)
	{
		Warning(log, "Requested Port '%d' was unavailable, will use Port '%d' instead", prevPort, port);
	}

	return true;
}

///
/// @brief Check if the port is in the valid range
/// @param     log   The logger of the caller to print///
/// @param[in] port  The port to be tested (port = -1 is ignored for testing)
/// @param[in] host  A hostname/IP-address to make reference to during logging
/// @return          True on success else false
///
inline bool isValidPort(QSharedPointer<Logger> log, int port, const QString& host)
{
	if ((port <= 0 || port > MAX_PORT) && port != -1)
	{
		Error(log, "Invalid port [%d] for host: [%s]! - Port must be in range [1 - %d]", port, QSTRING_CSTR(host), MAX_PORT);
		return false;
	}
	return true;
}

///
/// @brief Get host and port from an host address
/// @param[in]     address Hostname or IP-address with or without port (e.g. 192.168.1.100:4711, 2003:e4:c73a:8e00:d5bb:dc3c:50cb:c76e, hyperion.fritz.box)
/// @param[in/out] host    The resolved hostname or IP-address
/// @param[in/out] port    The resolved port, if available.
/// @return        True on success else false
///
inline bool resolveHostPort(const QString& address, QString& host, int& port)
{
	if (address.isEmpty())
	{
		return false;
	}

	QString testUrl;
	if (address.at(0) != '[' && address.count(':') > 1)
	{
		testUrl = QString("http://[%1]").arg(address);
	}
	else
	{
		testUrl = QString("http://%1").arg(address);
	}

	QUrl const url(testUrl);
	if (!url.isValid())
	{
		return false;
	}

	host = url.host();
	if (url.port() != -1)
	{
		port = url.port();
	}
	return true;
}

}
