// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "networkmanager.h"

#include <QDebug>
#include <QNetworkInterface>
#ifndef Q_OS_WIN // there it brings in windows.h, whose "interface" macro breaks this file
#include <qplatformdefs.h> // MEEGO_EDITION_HARMATTAN
#endif

#ifdef Q_OS_SYMBIAN
#include <sys/socket.h>
#include <net/if.h>
#include <string.h>
#endif

NetworkManager::NetworkManager(QObject *parent)
    : QObject(parent), m_session(0), m_online(false), m_prefixLength(24)
{
}

QString NetworkManager::connectionName() const
{
    return configuration().name();
}

// The access point (IAP) actually in use. The session itself is often opened
// on a service network (SNAP, e.g. "Internet") or a user-choice configuration;
// those only name a group of access points, see the Qt bearermonitor example.
QNetworkConfiguration NetworkManager::configuration() const
{
    if (!m_session)
        return QNetworkConfiguration();
    QNetworkConfiguration config = m_session->configuration();
    if (config.type() == QNetworkConfiguration::InternetAccessPoint)
        return config;
    const QString id = m_session->sessionProperty(QLatin1String("ActiveConfiguration")).toString();
    QNetworkConfiguration active = m_manager.configurationFromIdentifier(id);
    return active.isValid() ? active : config;
}

void NetworkManager::connectNetwork()
{
    if (m_session) {
        const QNetworkSession::State state = m_session->state();
        if (state == QNetworkSession::Connecting)
            return;
        if (m_session->isOpen() && state == QNetworkSession::Connected) {
            if (m_online)
                return;
            // Opened, but no IPv4 address was found then (e.g. DHCP not
            // done yet). The session is fine, so look again instead of
            // returning here forever.
            onSessionOpened();
            return;
        }
        // A session that lost its connection (out of WLAN range, AP switched
        // off) is not reused: start over with the current default
        // configuration, which the user may have changed meanwhile.
        m_session->disconnect(this);
        m_session->deleteLater();
        m_session = 0;
    }

    QNetworkConfiguration config = m_manager.defaultConfiguration();

    m_session = new QNetworkSession(config, this);
    connect(m_session, SIGNAL(opened()), this, SLOT(onSessionOpened()));
    connect(m_session, SIGNAL(closed()), this, SLOT(onSessionClosed()));
    connect(m_session, SIGNAL(error(QNetworkSession::SessionError)),
            this, SLOT(onSessionError(QNetworkSession::SessionError)));
    // Losing the link is reported via stateChanged/error(SessionAbortedError),
    // not necessarily via closed(). Roaming signals are deliberately not
    // connected, so Qt does not migrate the session to another access point.
    connect(m_session, SIGNAL(stateChanged(QNetworkSession::State)),
            this, SLOT(onSessionStateChanged(QNetworkSession::State)));
    m_session->open();
}

void NetworkManager::onSessionOpened()
{
    setDefaultInterfaceForOpenC();
    detectLocalAddress();
    m_online = !m_localAddress.isNull();
    if (!m_online)
        qWarning() << "Network: session open but no IPv4 address found";
    emit onlineChanged();
}

void NetworkManager::onSessionClosed()
{
    goOffline("session closed");
}

void NetworkManager::onSessionError(QNetworkSession::SessionError error)
{
    qWarning() << "Network: session error" << int(error) << m_session->errorString();
    if (error == QNetworkSession::SessionAbortedError)
        goOffline("session aborted (connection lost)");
}

void NetworkManager::onSessionStateChanged(QNetworkSession::State state)
{
    if (state == QNetworkSession::Disconnected || state == QNetworkSession::NotAvailable)
        goOffline("connection lost");
}

// Going offline is reported once, however many of closed()/error()/
// stateChanged() announce it. Reconnecting is left to the user (refresh),
// like Qt's own Symbian examples do, so we never pop up connection dialogs
// in a loop.
void NetworkManager::goOffline(const char *reason)
{
    if (!m_online)
        return;
    qWarning() << "Network: offline -" << reason;
    m_online = false;
    m_localAddress = QHostAddress();
    resetDefaultInterfaceForOpenC();
    emit onlineChanged();
}

// Harmattan: neither the USB cable (usb0, developer mode) nor the operator's
// network (gprs0) has devices to talk to.
static bool isLocalNetwork(const QNetworkInterface &iface)
{
#ifdef MEEGO_EDITION_HARMATTAN
    const QString name = iface.name();
    return !name.startsWith(QLatin1String("usb")) && !name.startsWith(QLatin1String("gprs"))
            && !name.startsWith(QLatin1String("rmnet")) && !name.startsWith(QLatin1String("phonet"));
#else
    Q_UNUSED(iface);
    return true;
#endif
}

void NetworkManager::detectLocalAddress()
{
    m_localAddress = QHostAddress();
    m_prefixLength = 24;

    QList<QNetworkAddressEntry> entries;
    QNetworkInterface iface = m_session->interface();
    if (iface.isValid() && isLocalNetwork(iface))
        entries = iface.addressEntries();
    if (entries.isEmpty()) {
        foreach (const QNetworkInterface &i, QNetworkInterface::allInterfaces()) {
            if (!isLocalNetwork(i))
                continue;
            if (!(i.flags() & QNetworkInterface::IsUp) || (i.flags() & QNetworkInterface::IsLoopBack))
                continue;
            entries += i.addressEntries();
        }
    }

    foreach (const QNetworkAddressEntry &e, entries) {
        const QHostAddress a = e.ip();
        if (a.protocol() != QAbstractSocket::IPv4Protocol || a == QHostAddress::LocalHost)
            continue;
        m_localAddress = a;
        if (e.prefixLength() > 0 && e.prefixLength() <= 32)
            m_prefixLength = e.prefixLength();
        break;
    }
    // Never scan more than a /24, whatever the netmask says.
    if (m_prefixLength < 24)
        m_prefixLength = 24;
    qDebug() << "Network: local address" << m_localAddress.toString() << "/" << m_prefixLength;
}

void NetworkManager::setDefaultInterfaceForOpenC()
{
#ifdef Q_OS_SYMBIAN
    // The raw multicast socket uses Open C directly; bind Open C to the same
    // access point so it does not prompt or pick another connection.
    // setdefaultif() wants the access point (IAP) name, not a SNAP name.
    QByteArray name = configuration().name().toUtf8();
    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, name.constData(), sizeof(ifr.ifr_name) - 1);
    const int rc = setdefaultif(&ifr);
    if (rc != 0)
        qWarning() << "Network: Open C setdefaultif(" << name << ") failed:" << rc;
#endif
}

void NetworkManager::resetDefaultInterfaceForOpenC()
{
#ifdef Q_OS_SYMBIAN
    const int rc = setdefaultif(0);
    if (rc != 0)
        qWarning() << "Network: Open C setdefaultif(NULL) failed:" << rc;
#endif
}
