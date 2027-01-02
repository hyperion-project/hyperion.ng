#pragma once

#include <QEventLoop>
#include <QJsonArray>
#include <QPointer>
#include <QTimer>
#include <functional>
#include <memory>

#include <HyperionConfig.h>
#include <netutils/NetUtils.h>
#include <netutils/MdnsUtils.h>

#ifdef ENABLE_MDNS
#include <mdns/MdnsBrowser.h>
#include <mdns/MdnsServiceRegister.h>
#endif

namespace NetUtils {

///
/// @brief Trigger discovery of mDNS services
/// @param[in]     serviceType    Services to be discovered
///
inline void discoverMdnsServices(const QString& serviceType)
{
#ifdef ENABLE_MDNS
		QMetaObject::invokeMethod(MdnsBrowser::getInstance().data(), "browseForServiceType",
								  Qt::QueuedConnection, Q_ARG(QByteArray, MdnsServiceRegister::getServiceType(serviceType)));
#endif
}

inline QJsonArray getMdnsServicesDiscovered(const QString& serviceType)
{
#ifdef ENABLE_MDNS
	return MdnsBrowser::getInstance().data()->getServicesDiscoveredJson(
		MdnsServiceRegister::getServiceType(serviceType),
		MdnsServiceRegister::getServiceNameFilter(serviceType),
		DEFAULT_DISCOVER_TIMEOUT);
#else
	return {};
#endif
}

///
/// @brief Resolve a mDNS service name into an mDNS service record including mDNS hostname & port for the given service instance
/// @param[in/out] log             The logger of the caller to print
/// @param[in]     serviceInstance The service instance to be resolved
/// @return        A service record
///
#ifdef ENABLE_MDNS
inline QMdnsEngine::Record resolveMdnsServiceRecord(const QByteArray& serviceInstance)
{
	QMdnsEngine::Record serviceRecord;

	if (MdnsBrowser::isMdnsService(serviceInstance))
	{
		qRegisterMetaType<QMdnsEngine::Record>("QMdnsEngine::Record");

		MdnsBrowser* browser = MdnsBrowser::getInstance().get();
		QEventLoop loop;

		// Connect the signal to capture the resolved service record
		QObject::connect(browser, &MdnsBrowser::isServiceRecordResolved, &loop, [&serviceInstance, &serviceRecord, &loop](const QByteArray& resolvedServiceInstance, const QMdnsEngine::Record& resolvedServiceRecord) {
			if (serviceInstance == resolvedServiceInstance)
			{
				serviceRecord = resolvedServiceRecord;
				loop.quit();
			}
		});

		// Call the function asynchronously in MdnsBrowser's thread
		QMetaObject::invokeMethod(browser, "resolveServiceInstance",
								  Qt::QueuedConnection,  // Ensures it runs in the correct thread
								  Q_ARG(QByteArray, serviceInstance)
								  );

		// Wait for the result
		loop.exec();
	}
	return serviceRecord;
}
#endif

///
/// @brief Resolve an mDNS hostname into an IP-address. A given IP-address will be passed through
/// @param[in/out] log         The logger of the caller to print
/// @param[in]     hostname    The mDNS hostname to be resolved
/// @param[out]    hostAddress The resolved IP-Address
/// @return        True on success else false
///
inline bool resolveMdnsHostToAddress(QSharedPointer<Logger> log, QString &hostname, QAbstractSocket::NetworkLayerProtocol protocol = QAbstractSocket::AnyIPProtocol)
{
	if (hostname.isEmpty())
	{
		return false;
	}

	if (!MdnsUtils::isMdns(hostname))
	{
		Debug(log, "Given name [%s] is not an mDNS hostname, no mDNS resolution is required", QSTRING_CSTR(hostname));
		return true;
	}

#ifdef ENABLE_MDNS
	MdnsBrowser *browser = MdnsBrowser::getInstance().get();
	QEventLoop loop;

	QString address{hostname};
	// Connect the signal to capture the resolved address
	QObject::connect(browser, &MdnsBrowser::isFirstAddressResolved, &loop, [&hostname, &address, &loop](const QString &resolvedHostname, const QHostAddress &addr) {
				if (hostname == resolvedHostname)
				{
					address = addr.toString();
					loop.quit();
				} });

	qRegisterMetaType<QAbstractSocket::NetworkLayerProtocol>("QAbstractSocket::NetworkLayerProtocol");
	// Call the function asynchronously in MdnsBrowser's thread
	QMetaObject::invokeMethod(browser, "resolveFirstAddress",
							  Qt::QueuedConnection, // Ensures it runs in the correct thread
							  Q_ARG(QSharedPointer<Logger>, log),
							  Q_ARG(QString, hostname),
							  Q_ARG(QAbstractSocket::NetworkLayerProtocol, protocol));

	// Wait for the result
	loop.exec();

	if (address.isNull())
	{
		Debug(log, "Failed resolving mDNS hostname [%s] into an IP-address", QSTRING_CSTR(hostname));
		return false;
	}
	else
	{
		Debug(log, "Resolved mDNS hostname [%s] to IP-address [%s]", QSTRING_CSTR(hostname), QSTRING_CSTR(address));
		hostname = address;
	}
	return true;
#else
	Debug(log, "mDNS resolution is disabled, letting the operating system handle hostname [%s]!", QSTRING_CSTR(hostname));
	return true;
#endif
}

///
/// @brief Resolve a mDNS service- or hostname into an IP-address.
/// @param[in/out] log         The logger of the caller to print
/// @param[in/out] hostname    The mDNS service- or hostname to be resolved, if mDNS the input mdnsName is replaced with the resolved IP-address
/// @param[in/out] port        The port provided by the mDNS service, if not mDNS the input port is returned
/// @return        True on success else false
///
inline bool convertMdnsToIp(QSharedPointer<Logger> log, QString& mdnsName, int& port, QAbstractSocket::NetworkLayerProtocol protocol = QAbstractSocket::AnyIPProtocol)
{

	if (!MdnsUtils::isMdns(mdnsName))
	{
		Debug(log, "Given name [%s] is not an mDNS name, no mDNS resolution is required", QSTRING_CSTR(mdnsName));
		return true;
	}

#ifdef ENABLE_MDNS
	// 1. Treat mdnsName as service instance name that requires to be resolved into an mDNS-Hostname
	QString mdnsHostname{mdnsName};
	if (MdnsBrowser::isMdnsService(mdnsName))
	{
		Debug(log, "Given hostname [%s] is an mDNS service name, will try to resolve it into an mDNS hostname", QSTRING_CSTR(mdnsName));

		QMdnsEngine::Record const service = resolveMdnsServiceRecord(mdnsName.toUtf8());
		if (!service.target().isEmpty())
		{
			Info(log, "Resolved mDNS service [%s] to the mDNS hostname [%s], service port [%d]", QSTRING_CSTR(mdnsName), service.target().constData(), service.port());
			mdnsHostname = service.target();
			port = service.port();
		}
		else
		{
			Error(log, "Failed to resolve the mDNS service [%s] into an mDNS hostname!", QSTRING_CSTR(mdnsName));
			return false;
		}
	}

	qDebug() << "Input mdnsName:" << mdnsName;
	qDebug() << "Input mdnsHostname:" << mdnsHostname;

	QString address{mdnsHostname};
	// 2. Resolve the mDNS-Hostname into an IP-address
	if (NetUtils::resolveMdnsHostToAddress(log, address, protocol))
	{
			Info(log, "Successfully resolved mDNS hostname [%s] into IP-address [%s]", QSTRING_CSTR(mdnsHostname), QSTRING_CSTR(address));
	}
	else
	{
		// If mDNS resolver failed, let the OS resolve it
		Debug(log, "Cannot resolve IP-address for given mDNS hostname [%s], let the operation system handle it!", QSTRING_CSTR(mdnsHostname));
	}

	mdnsName = address;

	return true;
#else
	// Without ENABLE_MDNS, service instance names (e.g. "foo._hyperion._tcp.local") cannot
	// be resolved at all — the OS has no way to look up the SRV record.
	if (MdnsUtils::isMdnsService(mdnsName))
	{
		Error(log, "mDNS support is disabled: cannot resolve service instance [%s]. Enable MDNS support.", QSTRING_CSTR(mdnsName));
		return false;
	}
	// Plain .local hostnames may still be handled by the OS (Avahi, Bonjour, etc.).
	Debug(log, "mDNS support is disabled, letting the operating system handle hostname [%s].", QSTRING_CSTR(mdnsName));
	return true;
#endif
}

inline bool convertMdnsToIp(QSharedPointer<Logger> log, QString& mdnsName)
{
	int ignoredPort {MAX_PORT};
	return convertMdnsToIp(log, mdnsName, ignoredPort);
}

///
/// @brief Asynchronously resolve an mDNS service instance into an mDNS service record without blocking.
///
#ifdef ENABLE_MDNS
inline void resolveMdnsServiceRecordAsync(const QByteArray& serviceInstance,
                                          const QPointer<QObject>& context,
                                          std::function<void(const QMdnsEngine::Record&)> callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	if (!MdnsBrowser::isMdnsService(serviceInstance))
	{
		callback(QMdnsEngine::Record());
		return;
	}

	qRegisterMetaType<QMdnsEngine::Record>("QMdnsEngine::Record");

	MdnsBrowser* browser = MdnsBrowser::getInstance().get();
	auto* reqContext = new QObject(context.data());
	auto* timer = new QTimer(reqContext);
	timer->setSingleShot(true);
	auto completed = std::make_shared<bool>(false);

	QObject::connect(timer, &QTimer::timeout, reqContext, [context, reqContext, completed, callback]() {
		if (*completed)
		{
			return;
		}
		*completed = true;
		reqContext->deleteLater();
		if (!context.isNull())
		{
			callback(QMdnsEngine::Record());
		}
	});

	QObject::connect(browser, &MdnsBrowser::isServiceRecordResolved, reqContext,
		[serviceInstance, context, reqContext, timer, completed, callback](const QByteArray& resolvedServiceInstance, const QMdnsEngine::Record& resolvedServiceRecord) {
			if (*completed || serviceInstance != resolvedServiceInstance)
			{
				return;
			}
			*completed = true;
			timer->stop();
			reqContext->deleteLater();
			if (!context.isNull())
			{
				callback(resolvedServiceRecord);
			}
		});

	timer->start(DEFAULT_DISCOVER_TIMEOUT);

	QMetaObject::invokeMethod(browser, "resolveServiceInstance",
							  Qt::QueuedConnection,
							  Q_ARG(QByteArray, serviceInstance));
}
#endif

///
/// @brief Asynchronously resolve an mDNS hostname into an IP-address without blocking.
///
inline void resolveMdnsHostToAddressAsync(QSharedPointer<Logger> log,
                                          const QString& hostname,
                                          QAbstractSocket::NetworkLayerProtocol protocol,
                                          const QPointer<QObject>& context,
                                          std::function<void(bool, const QString&)> callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	if (hostname.isEmpty())
	{
		callback(false, hostname);
		return;
	}

	if (!MdnsUtils::isMdns(hostname))
	{
		Debug(log, "Given name [%s] is not an mDNS hostname, no mDNS resolution is required", QSTRING_CSTR(hostname));
		callback(true, hostname);
		return;
	}

#ifdef ENABLE_MDNS
	MdnsBrowser* browser = MdnsBrowser::getInstance().get();
	auto* reqContext = new QObject(context.data());
	auto* timer = new QTimer(reqContext);
	timer->setSingleShot(true);
	auto completed = std::make_shared<bool>(false);

	QObject::connect(timer, &QTimer::timeout, reqContext, [log, hostname, context, reqContext, completed, callback]() {
		if (*completed)
		{
			return;
		}
		*completed = true;
		reqContext->deleteLater();
		if (!context.isNull())
		{
			Debug(log, "Timed out resolving mDNS hostname [%s] into an IP-address", QSTRING_CSTR(hostname));
			callback(false, hostname);
		}
	});

	QObject::connect(browser, &MdnsBrowser::isFirstAddressResolved, reqContext,
		[log, hostname, context, reqContext, timer, completed, callback](const QString& resolvedHostname, const QHostAddress& addr) {
			if (*completed || hostname != resolvedHostname)
			{
				return;
			}
			*completed = true;
			timer->stop();
			reqContext->deleteLater();
			if (context.isNull())
			{
				return;
			}

			QString const address = addr.toString();
			if (address.isNull())
			{
				Debug(log, "Failed resolving mDNS hostname [%s] into an IP-address", QSTRING_CSTR(hostname));
				callback(false, hostname);
			}
			else
			{
				Debug(log, "Resolved mDNS hostname [%s] to IP-address [%s]", QSTRING_CSTR(hostname), QSTRING_CSTR(address));
				callback(true, address);
			}
		});

	timer->start(DEFAULT_ADDRESS_RESOLVE_TIMEOUT);

	qRegisterMetaType<QAbstractSocket::NetworkLayerProtocol>("QAbstractSocket::NetworkLayerProtocol");
	QMetaObject::invokeMethod(browser, "resolveFirstAddress",
							  Qt::QueuedConnection,
							  Q_ARG(QSharedPointer<Logger>, log),
							  Q_ARG(QString, hostname),
							  Q_ARG(QAbstractSocket::NetworkLayerProtocol, protocol));
#else
	Debug(log, "mDNS resolution is disabled, letting the operating system handle hostname [%s]!", QSTRING_CSTR(hostname));
	callback(true, hostname);
#endif
}

///
/// @brief Asynchronously resolve an mDNS service- or hostname into an IP-address without blocking.
///
inline void convertMdnsToIpAsync(QSharedPointer<Logger> log,
                                 const QString& mdnsName,
                                 int port,
                                 QAbstractSocket::NetworkLayerProtocol protocol,
                                 const QPointer<QObject>& context,
                                 std::function<void(bool, const QString&, int)> callback)
{
	if (!callback || context.isNull())
	{
		return;
	}

	if (!MdnsUtils::isMdns(mdnsName))
	{
		Debug(log, "Given name [%s] is not an mDNS name, no mDNS resolution is required", QSTRING_CSTR(mdnsName));
		callback(true, mdnsName, port);
		return;
	}

#ifdef ENABLE_MDNS
	auto resolveHost = [log, protocol, context, callback](const QString& mdnsHostname, int resolvedPort) {
		resolveMdnsHostToAddressAsync(log, mdnsHostname, protocol, context,
			[log, mdnsHostname, resolvedPort, context, callback](bool ok, const QString& address) {
				if (context.isNull())
				{
					return;
				}
				if (ok)
				{
					Info(log, "Successfully resolved mDNS hostname [%s] into IP-address [%s]", QSTRING_CSTR(mdnsHostname), QSTRING_CSTR(address));
					callback(true, address, resolvedPort);
				}
				else
				{
					// If mDNS resolver failed, let the OS resolve it
					Debug(log, "Cannot resolve IP-address for given mDNS hostname [%s], let the operation system handle it!", QSTRING_CSTR(mdnsHostname));
					callback(true, mdnsHostname, resolvedPort);
				}
			});
	};

	if (MdnsBrowser::isMdnsService(mdnsName))
	{
		Debug(log, "Given hostname [%s] is an mDNS service name, will try to resolve it into an mDNS hostname", QSTRING_CSTR(mdnsName));

		resolveMdnsServiceRecordAsync(mdnsName.toUtf8(), context,
			[log, mdnsName, port, context, callback, resolveHost](const QMdnsEngine::Record& service) {
				if (context.isNull())
				{
					return;
				}
				if (!service.target().isEmpty())
				{
					QString const mdnsHostname = service.target();
					int const servicePort = service.port();
					Info(log, "Resolved mDNS service [%s] to the mDNS hostname [%s], service port [%d]", QSTRING_CSTR(mdnsName), service.target().constData(), servicePort);
					resolveHost(mdnsHostname, servicePort);
				}
				else
				{
					Error(log, "Failed to resolve the mDNS service [%s] into an mDNS hostname!", QSTRING_CSTR(mdnsName));
					callback(false, mdnsName, port);
				}
			});
	}
	else
	{
		resolveHost(mdnsName, port);
	}
#else
	if (MdnsUtils::isMdnsService(mdnsName))
	{
		Error(log, "mDNS support is disabled: cannot resolve service instance [%s]. Enable MDNS support.", QSTRING_CSTR(mdnsName));
		callback(false, mdnsName, port);
		return;
	}
	Debug(log, "mDNS support is disabled, letting the operating system handle hostname [%s].", QSTRING_CSTR(mdnsName));
	callback(true, mdnsName, port);
#endif
}

inline void convertMdnsToIpAsync(QSharedPointer<Logger> log,
                                 const QString& mdnsName,
                                 const QPointer<QObject>& context,
                                 std::function<void(bool, const QString&, int)> callback)
{
	convertMdnsToIpAsync(std::move(log), mdnsName, MAX_PORT, QAbstractSocket::AnyIPProtocol, context, std::move(callback));
}

}
