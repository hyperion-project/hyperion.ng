#pragma once

#include <QAbstractSocket>
#include <QHostAddress>
#include <QSharedPointer>
#include <QString>

#include <utils/Logger.h>

namespace NetUtils {

///
/// @brief Resolve a hostname (DNS) or mDNS service-/hostname into an IP-address. A given IP-address will be passed through.
/// @param[in/out] log         The logger of the caller to print
/// @param[in]     hostname    The hostname/mDNS service name to be resolved
/// @param[out]    hostAddress The resolved IP-address
/// @param[in/out] port        The port provided by the mDNS service; if not mDNS the input port is unchanged
/// @param[in]     protocol    Preferred network layer protocol
/// @return        True on success else false
///
bool resolveHostToAddress(QSharedPointer<Logger> log, const QString& hostname, QHostAddress& hostAddress, int& port, QAbstractSocket::NetworkLayerProtocol protocol = QAbstractSocket::AnyIPProtocol);

bool resolveHostToAddress(QSharedPointer<Logger> log, const QString& hostname, QHostAddress& hostAddress);

} // namespace NetUtils
