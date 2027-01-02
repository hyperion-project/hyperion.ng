#include <netutils/HostResolver.h>

#include <QHostInfo>

#include <HyperionConfig.h>
#include <netutils/NetUtils.h>

#ifdef ENABLE_MDNS
#include <mdns/MdnsNetUtils.h>
#else
#include <netutils/MdnsUtils.h>
#endif

namespace NetUtils {

bool resolveHostToAddress(QSharedPointer<Logger> log, const QString& hostname, QHostAddress& hostAddress, int& port, QAbstractSocket::NetworkLayerProtocol protocol)
{
	QString resolvedHost{hostname};

#ifdef ENABLE_MDNS
	if (!convertMdnsToIp(log, resolvedHost, port, protocol))
	{
		return false;
	}
#else
	// Without ENABLE_MDNS, service instance names (e.g. "foo._hyperion._tcp.local") cannot
	// be resolved at all — the OS has no way to look up the SRV record.
	if (MdnsUtils::isMdnsService(resolvedHost))
	{
		Error(log, "mDNS support is disabled: cannot resolve service instance [%s]. Enable MDNS support.", QSTRING_CSTR(resolvedHost));
		return false;
	}
	if (MdnsUtils::isMdns(resolvedHost))
	{
		Debug(log, "mDNS support is disabled, letting the operating system handle hostname [%s].", QSTRING_CSTR(resolvedHost));
	}
#endif

	if (!hostAddress.setAddress(resolvedHost))
	{
		QHostInfo const hostInfo = QHostInfo::fromName(resolvedHost);
		if (hostInfo.error() != QHostInfo::NoError)
		{
			QString const errorText = QString("Failed resolving hostname [%1] into an IP-address. Error: [%2] %3")
										  .arg(hostname)
										  .arg(hostInfo.error())
										  .arg(hostInfo.errorString());
			Error(log, "%s", QSTRING_CSTR(errorText));
			return false;
		}
		hostAddress = hostInfo.addresses().at(0);
		Debug(log, "Successfully resolved hostname [%s] to IP-address [%s]", QSTRING_CSTR(hostname), QSTRING_CSTR(hostAddress.toString()));
	}
	return true;
}

bool resolveHostToAddress(QSharedPointer<Logger> log, const QString& hostname, QHostAddress& hostAddress)
{
	int ignoredPort{MAX_PORT};
	return resolveHostToAddress(log, hostname, hostAddress, ignoredPort);
}

} // namespace NetUtils
