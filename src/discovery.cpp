// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "discovery.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QStringList>
#include <QUrl>

#include "deviceinfo.h"
#include "favoritesmodel.h"
#include "httpclient.h"
#include "i18n.h"
#include "json.h"
#include "multicastreceiver.h"
#include "networkmanager.h"
#include "peermodel.h"
#include "settings.h"

static const int kMaxConcurrentScanJobs = 24;
// settings.discoveryTimeout is for the scan and the favourites. Answering an
// announcement and lookUp() (the user is waiting) need a phone's TLS handshake
// to go through, so for these it can only make the time longer.
static const int kAnnounceReplyTimeoutMs = 5000;
static const int kLookUpTimeoutMs = 8000;
// discover(): how long after the favourites were probed something must have
// confirmed a device, or the subnet is scanned. Same as the official app.
static const int kDiscoverGraceMs = 1000;
// The delays of announce().
static const int kAnnounceDelay1Ms = 100;
static const int kAnnounceDelay2Ms = 500;
static const int kAnnounceDelay3Ms = 2000;
// An announcement is sent as a burst of 3 (see announce()). The official app
// answers every message; a TLS handshake costs a phone more, so the rest of a
// burst is skipped while a register is running or after it succeeded.
static const int kAnnounceDedupWindowMs = 5000;
// Retrying a server or multicast listener that isn't running, doubling up to
// the maximum. It may never work: a mobile access point can refuse multicast.
static const int kHealMinDelayMs = 5000;
static const int kHealMaxDelayMs = 300000;

Discovery::Discovery(DeviceInfo *device, PeerModel *peers, FavoritesModel *favorites,
                     NetworkManager *network, Settings *settings, HttpClient *http,
                     QObject *parent)
    : QObject(parent),
      m_device(device), m_peers(peers), m_favorites(favorites), m_network(network),
      m_settings(settings),
      m_server(new HttpServer(this)),
      m_multicast(new MulticastReceiver(this)),
      m_udp(0),
      m_http(http),
      m_scanTotal(0), m_scanDone(0), m_activeScanJobs(0), m_activeFavoriteJobs(0),
      m_nextLookUpId(0), m_scanning(false), m_confirmed(false), m_serverEnabled(true),
      m_linkActive(false), m_linkEncrypted(false), m_healDelayMs(kHealMinDelayMs)
{
    m_device->setHttps(wantHttps()); // until the server actually starts
    m_device->setPort(m_settings->port());
    m_multicastGroup = m_settings->multicastGroup();
    connect(m_settings, SIGNAL(encryptionChanged()), this, SLOT(applyEncryption()));
    connect(m_settings, SIGNAL(portChanged()), this, SIGNAL(statusChanged()));
    connect(m_settings, SIGNAL(multicastGroupChanged()), this, SIGNAL(statusChanged()));
    m_server->addHandler(this);
    connect(m_device, SIGNAL(aliasChanged()), this, SLOT(onAliasChanged()));
    connect(m_network, SIGNAL(onlineChanged()), this, SLOT(onOnlineChanged()));
    connect(m_peers, SIGNAL(peerChanged(QString)), this, SLOT(onPeerConfirmed()));
    connect(m_multicast, SIGNAL(datagramReceived(QByteArray,QHostAddress,quint16)),
            this, SLOT(onDatagram(QByteArray,QHostAddress,quint16)));
    connect(m_multicast, SIGNAL(failed()), this, SLOT(onMulticastFailed()));
    connect(m_server, SIGNAL(probeFailed()), this, SLOT(onServerDead()));
    m_http->setAccessible(m_network->isOnline());
    m_tickTimer.setInterval(500);
    connect(&m_tickTimer, SIGNAL(timeout()), this, SLOT(onScanTick()));
    m_graceTimer.setSingleShot(true);
    m_graceTimer.setInterval(kDiscoverGraceMs);
    connect(&m_graceTimer, SIGNAL(timeout()), this, SLOT(onGraceTimer()));
    m_burstTimer.setSingleShot(true);
    m_burstTimer.setInterval(kAnnounceDelay1Ms + kAnnounceDelay2Ms + kAnnounceDelay3Ms);
    connect(&m_burstTimer, SIGNAL(timeout()), this, SLOT(finishScanIfDone()));
    m_healTimer.setSingleShot(true);
    connect(&m_healTimer, SIGNAL(timeout()), this, SLOT(onHealTimer()));
    qApp->installEventFilter(this);
}

int Discovery::scanProgress() const
{
    return m_scanTotal > 0 ? (m_scanDone * 100) / m_scanTotal : 0;
}

bool Discovery::isServerRunning() const
{
    return m_server->isListening();
}

// Like the official app: a port takes effect when the server restarts, and so
// does a multicast group (official doesn't say so for that one). The
// encryption and the alias apply at once here, so they never need this.
bool Discovery::needRestart() const
{
    return isServerRunning() && (m_device->port() != m_settings->port()
                                 || m_multicastGroup != m_settings->multicastGroup());
}

bool Discovery::isServerHttps() const
{
    return m_server->isListening() && m_server->isHttps();
}

bool Discovery::wantHttps() const
{
    // HttpServer falls back to http if it can't do https (no certificate).
    return m_linkActive ? m_linkEncrypted : m_settings->encryption();
}

void Discovery::setLinkEncryption(bool linkActive, bool encrypted)
{
    if (linkActive == m_linkActive && encrypted == m_linkEncrypted)
        return;
    m_linkActive = linkActive;
    m_linkEncrypted = encrypted;
    applyEncryption();
}

// Restarts a running server whose protocol no longer matches the settings
// (like the official app, which restarts its server for web share
// encryption). Requests in progress are aborted; peers learn the new
// protocol from the announcement. A stopped server uses it on its next start.
void Discovery::applyEncryption()
{
    const bool https = wantHttps();
    qDebug() << "Discovery: encryption" << (https ? "on" : "off")
             << (m_linkActive ? "(receive via link)" : "(settings)");
    if (!m_server->isListening()) {
        m_device->setHttps(https);
        return;
    }
    // isHttps() differs from https also when https is impossible: restarting
    // then only tries again (and logs why it can't).
    // The client certificate is optional only while browsers connect.
    if (m_server->isHttps() == https && (!https || m_server->clientCertRequired() == !m_linkActive))
        return;
    qDebug() << "Discovery: restarting the server as" << (https ? "https" : "http");
    startListening();
    if (isServerRunning())
        announce();
}

bool Discovery::isMulticastListening() const
{
    return m_multicast->isActive();
}

void Discovery::onOnlineChanged()
{
    if (!m_network->isOnline()) {
        qDebug() << "Discovery: offline, stopping";
        stopAll();
        // Nothing is reachable any more, and the next network may be another one.
        m_peers->clear();
        emit statusChanged();
        return;
    }
    // (Re)bind everything to the new connection: sockets created on the old
    // one are dead on Symbian even if they still report being open.
    m_http->closeIdle();
    m_http->setAccessible(true);
    resetUdpSocket(true);
    if (m_serverEnabled)
        startListening();
    else
        qDebug() << "Discovery: online, but the server was stopped by the user";
    // Only let the others know we're here (who answers joins the list). The
    // official app doesn't even announce until its Send tab opens, but a phone
    // can come back on a connection it lost. Looking for devices is up to the
    // Send page, see discover().
    if (isServerRunning())
        announce();
}

// (Re)starts the HTTP server and the multicast listener.
void Discovery::startListening()
{
    m_server->close();
    m_device->setPort(m_settings->port());
    m_multicastGroup = m_settings->multicastGroup();
    const bool https = wantHttps();
    if (m_server->listen(m_device->port(), https, !m_linkActive))
        m_device->setHttps(m_server->isHttps());
    else
        m_device->setHttps(https);
    startMulticast();
    m_healDelayMs = kHealMinDelayMs;
    scheduleHeal();
    emit statusChanged();
}

void Discovery::startMulticast()
{
    m_multicast->start(QHostAddress(m_multicastGroup), m_device->port(),
                       m_network->localAddress());
}

// Failing to start either listener, or losing the multicast socket, would
// otherwise leave us unreachable until the connection changes.
void Discovery::scheduleHeal()
{
    if (!m_serverEnabled || !m_network->isOnline()
            || (isServerRunning() && isMulticastListening())) {
        m_healTimer.stop();
        return;
    }
    if (m_healTimer.isActive())
        return;
    qDebug() << "Discovery: trying the" << (isServerRunning() ? "multicast listener" : "server")
             << "again in" << m_healDelayMs / 1000 << "s";
    m_healTimer.start(m_healDelayMs);
    m_healDelayMs = qMin(m_healDelayMs * 2, kHealMaxDelayMs);
}

void Discovery::onHealTimer()
{
    if (!m_serverEnabled || !m_network->isOnline())
        return;
    const bool serverDown = !isServerRunning();
    if (serverDown && m_server->listen(m_device->port(), wantHttps(), !m_linkActive))
        m_device->setHttps(m_server->isHttps());
    if (!isMulticastListening())
        startMulticast();
    if (serverDown && isServerRunning())
        announce();
    scheduleHeal();
    emit statusChanged();
}

void Discovery::onMulticastFailed()
{
    m_healDelayMs = kHealMinDelayMs;
    scheduleHeal();
    emit statusChanged();
}

// A server that silently stopped accepting (see HttpServer::probe()).
void Discovery::onServerDead()
{
    qWarning() << "Discovery: the server doesn't accept connections, restarting it";
    startListening();
    if (isServerRunning())
        announce();
}

// The official app checks its server whenever it comes to the foreground,
// connecting to the loopback address. We use the WLAN address: on Symbian a
// socket belongs to the access point, which may not reach loopback.
bool Discovery::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::ApplicationActivate && m_network->isOnline()) {
        const QHostAddress address = m_network->localAddress();
        m_server->probe(address.isNull() ? QHostAddress(QHostAddress::LocalHost) : address);
    }
    return QObject::eventFilter(watched, event);
}

void Discovery::stopListening()
{
    m_healTimer.stop();
    m_multicast->stop();
    m_server->close();
    m_recentReplies.clear();
    emit statusChanged();
}

void Discovery::startServer()
{
    m_serverEnabled = true;
    if (!m_network->isOnline()) {
        // onOnlineChanged() starts it once connected.
        m_network->connectNetwork();
        return;
    }
    startListening();
    if (isServerRunning())
        announce();
}

void Discovery::stopServer()
{
    m_serverEnabled = false;
    stopListening();
}

void Discovery::restartServer()
{
    startServer();
}

// Let the others pick up our new name right away.
void Discovery::onAliasChanged()
{
    if (m_network->isOnline() && isServerRunning())
        announce();
}

void Discovery::stopAll()
{
    // Requests made while offline fail at once instead of possibly showing a
    // connection dialog. This also closes the connections kept for later.
    m_http->setAccessible(false);
    stopListening();
    abortJobs();
    resetUdpSocket(false);
    m_tickTimer.stop();
}

// Drops all pending HTTP jobs and ends a running discover() or scan() without
// completing it.
void Discovery::abortJobs()
{
    // abort() emits finished() synchronously; with m_jobs already cleared
    // onReplyFinished() only deletes the replies (no retries, no UDP replies).
    QList<HttpReply *> replies = m_jobs.keys();
    QList<quint32> lookUpIds;
    QStringList lookUpIps;
    foreach (const Job &job, m_jobs) {
        if (job.kind == LookUpJob) {
            lookUpIds.append(job.lookUpId);
            lookUpIps.append(job.ip);
        }
    }
    m_jobs.clear();
    foreach (HttpReply *reply, replies)
        reply->abort();

    m_scanQueue.clear();
    m_activeScanJobs = 0;
    m_activeFavoriteJobs = 0;
    m_graceTimer.stop();
    m_burstTimer.stop();
    if (m_scanning) {
        m_scanning = false;
        emit scanningChanged();
    }
    for (int i = 0; i < lookUpIds.size(); ++i)
        emit lookUpFinished(lookUpIds.at(i), lookUpIps.at(i), QString(),
                            I18n::text("symbisend.errors.connectionLost"));
}

void Discovery::refresh()
{
    if (!m_network->isOnline()) {
        qWarning() << "Discovery: refresh requested while offline, connecting";
        m_network->connectNetwork();
        return;
    }
    if (m_scanning)
        return;
    m_peers->clear();
    // A device that just multicast must be able to come back on the list.
    m_recentReplies.clear();
    discover();
}

// Like the official app's discover_staged(), cheapest first: announcing makes
// the others register with us, and the favourites are asked directly. Scanning
// the subnet is the fallback for networks that don't carry multicast, and runs
// only if nothing was confirmed within a second of probing the favourites. Any
// confirmation counts, of a new or a known device: it proves the cheap stages
// work here.
void Discovery::discover()
{
    if (!m_network->isOnline() || m_scanning)
        return;
    m_scanning = true;
    m_confirmed = false;
    m_scanTotal = 0;
    m_scanDone = 0;
    qDebug() << "Discovery: looking for devices," << m_favorites->favorites().size() << "favourite(s)";
    emit scanningChanged();
    emit scanProgressChanged();

    // Without our server nobody could answer an announcement.
    if (isServerRunning()) {
        announce();
        m_burstTimer.start();
    }
    foreach (const Favorite &favorite, m_favorites->favorites())
        startJob(FavoriteJob, favorite.ip, favorite.port, QLatin1String("https"),
                 favorite.fingerprint);
    if (m_activeFavoriteJobs == 0)
        m_graceTimer.start();
}

void Discovery::onPeerConfirmed()
{
    m_confirmed = true;
}

void Discovery::onGraceTimer()
{
    if (m_confirmed) {
        qDebug() << "Discovery: devices answered, no subnet scan needed";
        finishScanIfDone();
    } else {
        scanSubnet();
    }
}

// ---------------------------------------------------------------- multicast

void Discovery::announce()
{
    // Same burst as the official app (delays of 100, 500 and 2000 ms before
    // each message): UDP may be lost and peers may not be ready to answer yet.
    QTimer::singleShot(kAnnounceDelay1Ms, this, SLOT(sendAnnouncement()));
    QTimer::singleShot(kAnnounceDelay1Ms + kAnnounceDelay2Ms, this, SLOT(sendAnnouncement()));
    QTimer::singleShot(kAnnounceDelay1Ms + kAnnounceDelay2Ms + kAnnounceDelay3Ms,
                       this, SLOT(sendAnnouncement()));
}

void Discovery::sendAnnouncement()
{
    // The burst's timers outlive stopServer() and going offline: don't
    // announce a server that isn't there, or write to a dead connection.
    if (!m_network->isOnline() || !isServerRunning())
        return;
    sendDatagram(Json::serialize(m_device->toAnnounceMap(true)));
}

void Discovery::replyViaUdp()
{
    if (!m_network->isOnline())
        return;
    sendDatagram(Json::serialize(m_device->toAnnounceMap(false)));
}

void Discovery::sendDatagram(const QByteArray &data)
{
    if (!m_udp)
        resetUdpSocket(true);
    if (m_udp->writeDatagram(data, QHostAddress(m_multicastGroup), m_device->port()) < 0)
        qWarning() << "Discovery: multicast send failed:" << m_udp->errorString();
}

// The sending socket's engine is created on the first writeDatagram() and,
// on Symbian, tied to the connection that was up then. close() does not
// drop that engine for a socket that was never bound (it stays in
// UnconnectedState), so a socket from an earlier connection keeps writing
// into the dead one. Replace the whole object instead.
void Discovery::resetUdpSocket(bool create)
{
    if (m_udp) {
        m_udp->deleteLater();
        m_udp = 0;
    }
    if (create)
        m_udp = new QUdpSocket(this);
}

void Discovery::onDatagram(const QByteArray &data, const QHostAddress &sender, quint16)
{
    // An answer would give a port nobody listens on. Multicast can outlive the
    // server, which may have failed to start or died (see scheduleHeal()).
    if (!isServerRunning())
        return;

    bool ok = false;
    QVariantMap map = Json::parseObject(data, &ok);
    if (!ok) {
        qWarning() << "Discovery: invalid multicast datagram from" << sender.toString();
        return;
    }
    const QString fingerprint = map.value(QLatin1String("fingerprint")).toString();
    if (fingerprint == m_device->fingerprint())
        return; // our own announcement looped back

    // The official app requires all three. Protocol v1 devices, which we can't
    // exchange files with, send none of them, so they aren't answered or listed.
    if (!map.contains(QLatin1String("version")) || !map.contains(QLatin1String("port"))
            || !map.contains(QLatin1String("protocol")))
        return;

    // The announcement carries no IP. If the socket couldn't tell us the
    // sender, use the address we already know for this device, if any.
    QString ip = sender.isNull() ? QString() : sender.toString();
    if (ip.isEmpty()) {
        Peer known;
        if (m_peers->find(fingerprint, &known))
            ip = known.ip;
    }

    // Not stored yet: like the official app, a device that multicasts is
    // stored only once our register request to it has succeeded - over https
    // pinned to the fingerprint it multicast, so a device can't pose as
    // another one by copying its fingerprint.
    const Peer peer = PeerModel::peerFromMap(map, ip, m_device->port(),
                                             QLatin1String("https"), QLatin1String("multicast"));

    const bool isAnnounce = map.value(QLatin1String("announce")).toBool();
    const QDateTime now = QDateTime::currentDateTime();
    // Forget old entries, then skip the repeated messages of one burst.
    QMutableHashIterator<QString, QDateTime> it(m_recentReplies);
    while (it.hasNext()) {
        if (it.next().value().msecsTo(now) >= kAnnounceDedupWindowMs)
            it.remove();
    }
    if (m_recentReplies.contains(peer.fingerprint))
        return;
    m_recentReplies.insert(peer.fingerprint, now);

    if (ip.isEmpty()) {
        if (isAnnounce)
            replyViaUdp(); // the spec's fallback: answer by multicast
        return;
    }
    const bool https = peer.protocol == QLatin1String("https");
    // A UDP answer (not an announcement) is checked the same way, but a
    // failure isn't answered by multicast again.
    startJob(AnnounceReplyJob, peer.ip, peer.port, peer.protocol,
             https ? peer.fingerprint : QString(), isAnnounce, peer.fingerprint);
}

// ---------------------------------------------------------------- HTTP client

void Discovery::scan()
{
    if (m_scanning)
        return;
    m_scanning = true;
    emit scanningChanged();
    scanSubnet();
}

void Discovery::scanSubnet()
{
    QHostAddress local = m_network->localAddress();
    if (local.isNull()) {
        qWarning() << "Discovery: no local address, cannot scan";
        finishScanIfDone();
        return;
    }
    const int prefix = m_network->prefixLength();
    const quint32 mask = prefix >= 32 ? 0xffffffffu : ~((1u << (32 - prefix)) - 1);
    const quint32 self = local.toIPv4Address();
    const quint32 network = self & mask;
    const quint32 broadcast = network | ~mask;

    m_scanQueue.clear();
    for (quint32 a = network + 1; a < broadcast; ++a) {
        if (a != self)
            m_scanQueue.append(QHostAddress(a).toString());
    }
    m_scanTotal = m_scanQueue.size();
    m_scanDone = 0;
    qDebug() << "Discovery: scanning" << m_scanTotal << "hosts in"
             << QHostAddress(network).toString() + "/" + QString::number(prefix);
    emit scanProgressChanged();
    m_tickTimer.start();
    pumpScanQueue();
}

quint32 Discovery::lookUp(const QString &ip, int port, const QString &expectedFingerprint)
{
    if (port == 0)
        port = m_settings->port();
    if (++m_nextLookUpId == 0)
        ++m_nextLookUpId; // 0 is not a valid ID
    const quint32 lookupId = m_nextLookUpId;
    startJob(LookUpJob, ip, port, QLatin1String("https"), expectedFingerprint,
             false, QString(), lookupId);
    return lookupId;
}

void Discovery::pumpScanQueue()
{
    while (m_activeScanJobs < kMaxConcurrentScanJobs && !m_scanQueue.isEmpty())
        startJob(ScanJob, m_scanQueue.takeFirst(), m_settings->port(), QLatin1String("https"));
    finishScanIfDone();
}

void Discovery::startJob(JobKind kind, const QString &ip, int port, const QString &protocol,
                         const QString &expectedFingerprint, bool udpFallback,
                         const QString &announcer, quint32 lookUpId)
{
    QUrl url;
    url.setScheme(protocol);
    url.setHost(ip);
    url.setPort(port);
    url.setPath(QLatin1String("/api/localsend/v2/register"));

    HttpReply *reply = m_http->post(url, "application/json", Json::serialize(m_device->toRegisterMap()),
                                    expectedFingerprint);
    connect(reply, SIGNAL(finished()), this, SLOT(onReplyFinished()));

    Job job;
    job.kind = kind;
    job.ip = ip;
    job.port = port;
    job.protocol = protocol;
    const int timeoutMs = m_settings->discoveryTimeout();
    job.deadline = QDateTime::currentDateTime().addMSecs(
                kind == LookUpJob ? qMax(timeoutMs, kLookUpTimeoutMs)
                                  : kind == AnnounceReplyJob ? qMax(timeoutMs, kAnnounceReplyTimeoutMs)
                                                             : timeoutMs);
    job.timedOut = false;
    job.expectedFingerprint = expectedFingerprint;
    job.udpFallback = udpFallback;
    job.certRejected = false;
    job.announcer = announcer;
    job.lookUpId = lookUpId;
    m_jobs.insert(reply, job);
    if (kind == ScanJob)
        ++m_activeScanJobs;
    else if (kind == FavoriteJob)
        ++m_activeFavoriteJobs;
    if (!m_tickTimer.isActive())
        m_tickTimer.start();
}

static QString notFoundError(const QString &ip)
{
    return I18n::text("symbisend.errors.noDeviceAt", I18n::args("ip", ip));
}

void Discovery::onScanTick()
{
    const QDateTime now = QDateTime::currentDateTime();
    QList<HttpReply *> expired;
    for (QHash<HttpReply *, Job>::iterator it = m_jobs.begin(); it != m_jobs.end(); ++it) {
        if (!it.value().timedOut && it.value().deadline < now) {
            it.value().timedOut = true;
            expired.append(it.key());
        }
    }
    // abort() emits finished() synchronously, so do it outside the iteration.
    foreach (HttpReply *reply, expired)
        reply->abort();

    if (m_jobs.isEmpty() && !m_scanning)
        m_tickTimer.stop();
}

// No (LocalSend) server at that address: not worth logging during a scan.
static bool isNothingThere(HttpReply::Error error, bool timedOut)
{
    return timedOut || error == HttpReply::ConnectFailed || error == HttpReply::TimedOut
            || error == HttpReply::Aborted;
}

void Discovery::onReplyFinished()
{
    HttpReply *reply = qobject_cast<HttpReply *>(sender());
    if (!reply)
        return;
    reply->deleteLater();
    if (!m_jobs.contains(reply))
        return;
    Job job = m_jobs.take(reply);
    if (job.kind == ScanJob)
        --m_activeScanJobs;
    else if (job.kind == FavoriteJob)
        --m_activeFavoriteJobs;

    const HttpReply::Error error = reply->error();
    // An error status is an answer to HttpReply, but no device to us.
    const bool failed = error != HttpReply::NoError || reply->status() < 200 || reply->status() > 299;

    if (error != HttpReply::NoError && !m_network->isOnline()) {
        // Don't start more requests (scan queue, http retries) on a dead
        // connection: each would just fail. NetworkManager reports offline
        // separately and stopAll() cleans up the rest.
        qWarning() << "Discovery: network lost (" << reply->errorString() << ") - stopping scan";
        abortJobs();
        if (job.kind == LookUpJob)
            emit lookUpFinished(job.lookUpId, job.ip, QString(),
                                I18n::text("symbisend.errors.connectionLost"));
        return;
    }

    // A certificate is refused, and nothing sent, if it is invalid or, when
    // answering a device, not the one with the fingerprint it multicast.
    if (error == HttpReply::CertificateRejected) {
        qWarning() << "Discovery: certificate of" << job.ip << "rejected:" << reply->errorString();
        job.certRejected = true;
    }
    // Over https the peer's identity is its certificate's hash (the spec:
    // the body's fingerprint is "ignored in HTTPS mode").
    const QString certFingerprint = reply->peerFingerprint();

    QString fingerprint; // of the device that answered
    if (!failed) {
        bool ok = false;
        QVariantMap map = Json::parseObject(reply->body(), &ok);
        if (ok && !certFingerprint.isEmpty())
            map.insert(QLatin1String("fingerprint"), certFingerprint);
        if (ok)
            fingerprint = map.value(QLatin1String("fingerprint")).toString();
        // Over http there is no certificate to prove the identity, so a
        // pinned lookup only checks the fingerprint the device advertises.
        if (ok && job.protocol == QLatin1String("http")
                && !job.expectedFingerprint.isEmpty()
                && fingerprint.toUpper() != job.expectedFingerprint.toUpper()) {
            qWarning() << "Discovery:" << job.ip << "http fingerprint mismatch: expected"
                       << job.expectedFingerprint.toUpper() << "got"
                       << (fingerprint.isEmpty() ? QString::fromLatin1("none") : fingerprint)
                       << "- ignored";
            job.certRejected = true;
            fingerprint.clear();
        } else if (ok && job.protocol == QLatin1String("http")
                   && !job.expectedFingerprint.isEmpty()) {
            // Keep the peer under the saved identity, whatever case the body used.
            fingerprint = job.expectedFingerprint.toUpper();
            map.insert(QLatin1String("fingerprint"), fingerprint);
        }
        if (ok && !job.certRejected && fingerprint != m_device->fingerprint()) {
            map.insert(QLatin1String("protocol"), job.protocol); // the one that actually worked
            map.insert(QLatin1String("port"), job.port);
            const char *source = job.kind == ScanJob ? "scan"
                               : job.kind == FavoriteJob ? "favorite"
                               : job.kind == LookUpJob ? "address" : "announce";
            m_peers->upsert(PeerModel::peerFromMap(map, job.ip, job.port, job.protocol,
                                                   QLatin1String(source)));
        } else if (!ok) {
            qWarning() << "Discovery:" << job.ip << "answered with invalid JSON";
        }
    } else if (job.certRejected) {
        // Logged already; no http retry, no UDP answer.
    } else if (job.kind != AnnounceReplyJob && job.protocol == QLatin1String("https")
               && !job.timedOut && error == HttpReply::HandshakeFailed) {
        // Something is there, but doesn't speak TLS: probably a LocalSend instance
        // with encryption disabled. Retry over HTTP with the same lookup ID.
        startJob(job.kind, job.ip, job.port, QLatin1String("http"), job.expectedFingerprint,
                 job.udpFallback, job.announcer, job.lookUpId);
        return;
    } else if (!isNothingThere(error, job.timedOut) || job.kind != ScanJob) {
        qDebug() << "Discovery:" << job.ip << job.protocol << "failed:"
                 << (error == HttpReply::NoError ? QString::fromLatin1("status %1").arg(reply->status())
                                                 : reply->errorString());
    }

    // The burst covers peers that aren't ready yet: let its next message try
    // again. A refused certificate stays refused, so that isn't retried.
    if (job.kind == AnnounceReplyJob && fingerprint.isEmpty() && !job.certRejected)
        m_recentReplies.remove(job.announcer);

    if (job.kind == AnnounceReplyJob && job.udpFallback && !job.certRejected
            && failed) {
        // The announcing peer told us its protocol, so there is no point in
        // switching it (the official app does not either). Fall back to UDP.
        replyViaUdp();
    }

    if (job.kind == LookUpJob) {
        QString why;
        if (job.certRejected) {
            if (job.protocol == QLatin1String("http"))
                why = I18n::text("symbisend.errors.fingerprintMismatch", I18n::args("ip", job.ip));
            else
                why = I18n::text("symbisend.errors.certificateRejected", I18n::args("ip", job.ip));
        } else if (fingerprint.isEmpty())
            why = notFoundError(job.ip);
        else if (fingerprint == m_device->fingerprint())
            why = I18n::text("symbisend.errors.ownAddress");
        emit lookUpFinished(job.lookUpId, job.ip, why.isEmpty() ? fingerprint : QString(), why);
    }

    if (job.kind == ScanJob) {
        ++m_scanDone;
        emit scanProgressChanged();
        pumpScanQueue();
    }

    if (job.kind == FavoriteJob && m_activeFavoriteJobs == 0)
        m_graceTimer.start();
}

// The stages of discover() overlap: the announcement burst outlasts the grace
// period, and a subnet scan may outlast the burst.
void Discovery::finishScanIfDone()
{
    if (!m_scanning || m_activeFavoriteJobs > 0 || m_graceTimer.isActive() || m_burstTimer.isActive()
            || !m_scanQueue.isEmpty() || m_activeScanJobs > 0)
        return;
    m_scanning = false;
    qDebug() << "Discovery: finished looking for devices," << m_peers->rowCount() << "device(s) known";
    emit scanningChanged();
}

// ---------------------------------------------------------------- HTTP server

static bool isRegisterPath(const QString &path)
{
    return path == QLatin1String("/api/localsend/v2/register");
}

static bool isInfoPath(const QString &path)
{
    // Like the official app: its versions up to 1.17 speak v2 but probe /v1/info.
    return path == QLatin1String("/api/localsend/v2/info")
            || path == QLatin1String("/api/localsend/v1/info");
}

bool Discovery::handles(const HttpRequest &request) const
{
    return isRegisterPath(request.path) || isInfoPath(request.path);
}

int Discovery::maxBufferedBodySize(const HttpRequest &request) const
{
    // Registration carries only a small device record; cap it well below the
    // generic 1 MiB buffered-body limit (as LocalSend 1.19.1 does).
    if (request.method == QLatin1String("POST") && isRegisterPath(request.path))
        return 64 * 1024;
    return HttpHandler::maxBufferedBodySize(request);
}

HttpResponse Discovery::handleRequest(const HttpRequest &request)
{
    HttpResponse response;
    const bool isRegister = isRegisterPath(request.path);
    const bool isInfo = isInfoPath(request.path);

    if (isRegister && request.method == QLatin1String("POST")) {
        bool ok = false;
        QVariantMap map = Json::parseObject(request.body, &ok);
        if (!ok) {
            response.status = 400;
            response.body = "{\"message\":\"Invalid body\"}";
            return response;
        }
        const QString claimed = map.value(QLatin1String("fingerprint")).toString();
        const QString proven = request.senderFingerprint(claimed);
        if (proven.isEmpty() || claimed.toUpper() != proven.toUpper()) {
            // Like the official app: answered, but not stored. Over https the
            // claim must be the client certificate's hash; a client without a
            // certificate (only while "Receive via link" runs) proves nothing.
            qWarning() << "Discovery: ignoring register from" << request.remoteAddress.toString()
                       << "- claimed fingerprint is not proven by a client certificate";
        } else if (claimed != m_device->fingerprint()) {
            m_peers->upsert(PeerModel::peerFromMap(map, request.remoteAddress.toString(),
                                                   m_settings->port(), QLatin1String("https"),
                                                   QLatin1String("register")));
        }
        response.body = Json::serialize(m_device->toRegisterMap());
        return response;
    }
    if (isInfo && request.method == QLatin1String("GET")) {
        response.body = Json::serialize(m_device->toRegisterMap());
        return response;
    }

    response.status = 405;
    response.body = "{\"message\":\"Method not allowed\"}";
    return response;
}
