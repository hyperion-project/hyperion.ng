#ifndef MDNS_BROWSER_H
#define MDNS_BROWSER_H

#include <chrono>
#include <functional>

#include <netutils/MdnsUtils.h>

#include <qmdnsengine/server.h>
#include <qmdnsengine/service.h>

#include <qmdnsengine/browser.h>
#include <qmdnsengine/cache.h>
#include <qmdnsengine/resolver.h>
#include <qmdnsengine/dns.h>
#include <qmdnsengine/record.h>

// Qt includes
#include <QObject>
#include <QByteArray>
#include <QString>
#include <QMap>
#include <QJsonArray>
#include <QPointer>
#include <QSharedPointer>
#include <QScopedPointer>
#include <QLoggingCategory>

// Utility includes
#include <utils/Logger.h>

Q_DECLARE_LOGGING_CATEGORY(mdns_browser)

namespace {
	constexpr std::chrono::milliseconds DEFAULT_DISCOVER_TIMEOUT{ 500 };
	constexpr std::chrono::milliseconds DEFAULT_ADDRESS_RESOLVE_TIMEOUT{ 1000 };
} // End of constants

class MdnsBrowser : public QObject
{
	Q_OBJECT

private:
	///
	/// @brief Browse for hyperion services in bonjour, constructed from HyperionDaemon
	///        Searching for hyperion http service by default
	///
	// Run MdnsBrowser as singleton
	explicit MdnsBrowser(QObject* parent = nullptr);
	MdnsBrowser(const MdnsBrowser&) = delete;
	MdnsBrowser(MdnsBrowser&&) = delete;
	MdnsBrowser& operator=(const MdnsBrowser&) = delete;
	MdnsBrowser& operator=(MdnsBrowser&&) = delete;

	static QSharedPointer<MdnsBrowser> instance;

public:
	 static QSharedPointer<MdnsBrowser>& getInstance(QThread* externalThread = nullptr);
	 static void destroyInstance();
	~MdnsBrowser() override;

	QMdnsEngine::Service getFirstService(const QByteArray& serviceType, const QString& filter = ".*", std::chrono::milliseconds waitTime = DEFAULT_DISCOVER_TIMEOUT) const;
	QJsonArray getServicesDiscoveredJson(const QByteArray& serviceType, const QString& filter = ".*", std::chrono::milliseconds waitTime = std::chrono::milliseconds{ 0 }) const;

	/// @brief Asynchronously discover services of type @p serviceType matching @p filter without blocking.
	/// @p callback is invoked on @p context's thread when results are found or retries are exhausted.
	/// If @p context is destroyed before completion, discovery is aborted and @p callback is not called.
	void discoverServicesAsync(const QByteArray& serviceType,
	                           const QString& filter,
	                           std::chrono::milliseconds waitTime,
	                           const QPointer<QObject>& context,
	                           std::function<void(QJsonArray)> callback) const;

	/// @see MdnsUtils::isMdns
	static inline bool isMdns(const QString& mdnsName)        { return MdnsUtils::isMdns(mdnsName); }
	/// @see MdnsUtils::isMdnsService
	static inline bool isMdnsService(const QString& mdnsServiceName) { return MdnsUtils::isMdnsService(mdnsServiceName); }

	void printCache(const QByteArray &name = QByteArray(), quint16 type = QMdnsEngine::ANY) const;

public slots:

	void stop(); // Stop _server and _cache in the right thread

	///
	/// @brief Browse for a service of type
	///
	void browseForServiceType(const QByteArray& serviceType);

	void resolveServiceInstance(const QByteArray& serviceInstance, std::chrono::milliseconds waitTime = DEFAULT_DISCOVER_TIMEOUT) const;

	void resolveFirstAddress(QSharedPointer<Logger> log, const QString& hostname, std::chrono::milliseconds timeout = DEFAULT_ADDRESS_RESOLVE_TIMEOUT);
	void resolveFirstAddress(QSharedPointer<Logger> log, const QString& hostname, QAbstractSocket::NetworkLayerProtocol protocol);
	void resolveFirstAddress(QSharedPointer<Logger> log, const QString& hostname, QAbstractSocket::NetworkLayerProtocol protocol, std::chrono::milliseconds timeout);

Q_SIGNALS:

	/**
	 * @brief Indicate that the specified service was updated
	 *
	 * This signal is emitted when the SRV record for a service (identified by
	 * its name and type) or a TXT record has changed.
	 */
	void serviceFound(const QMdnsEngine::Service& service);

	/**
	 * @brief Indicate that the specified service was removed
	 *
	 * This signal is emitted when an essential record (PTR or SRV) is
	 * expiring from the cache. This will also occur when an updated PTR or
	 * SRV record is received with a TTL of 0.
	 */
	void serviceRemoved(const QMdnsEngine::Service& service);

	void isAddressResolved(QString hostname, QHostAddress address);
	void isFirstAddressResolved(QString hostname, QHostAddress address);

	void isServiceRecordResolved(QByteArray serviceInstance, QMdnsEngine::Record serviceRecord) const;

	///
	/// @emits when the mDNS browser has completed its stop/cleanup
	///
	void isStopped();

private slots:

	void initMdns();

	void onServiceAdded(const QMdnsEngine::Service& service);
	void onServiceUpdated(const QMdnsEngine::Service& service) const;
	void onServiceRemoved(const QMdnsEngine::Service& service);

	void onHostNameResolved(QString hostname, QHostAddress address) const;

private:
	QJsonArray queryServicesJson(const QByteArray& serviceType, const QRegularExpression& regEx) const;

	/// The logger instance for mDNS-Service
	QSharedPointer<Logger> _log;

	QScopedPointer<QMdnsEngine::Server, QScopedPointerDeleteLater> _server;
	QScopedPointer<QMdnsEngine::Cache, QScopedPointerDeleteLater> _cache;

	QMap<QByteArray, QSharedPointer<QMdnsEngine::Browser>> _browsedServiceTypes;
};

#endif // MDNSBROWSER_H
