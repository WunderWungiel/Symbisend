// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "tlssession.h"

#include <QDebug>

#include <string.h>

#include "tlsrandom.h"
#include "verification.h"

extern "C" {
#include "mbedtls/error.h"
#include "mbedtls/md.h"
#include "mbedtls/pk.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
}

// Plaintext read per mbedtls_ssl_read() call: one full TLS record.
static const int kReadChunk = 16384;

struct TlsConfigPrivate
{
    mbedtls_ssl_config conf;
    mbedtls_x509_crt cert;
    mbedtls_pk_context key;
    bool requirePeerCert;
};

// mbedTLS parses PEM only from a NUL-terminated buffer whose length counts
// the NUL.
static QByteArray pemBuffer(const QByteArray &pem)
{
    QByteArray b = pem;
    if (!b.endsWith('\0'))
        b.append('\0');
    return b;
}

TlsConfig::TlsConfig()
    : d(new TlsConfigPrivate)
{
    mbedtls_ssl_config_init(&d->conf);
    mbedtls_x509_crt_init(&d->cert);
    mbedtls_pk_init(&d->key);
}

TlsConfig::~TlsConfig()
{
    mbedtls_ssl_config_free(&d->conf);
    mbedtls_x509_crt_free(&d->cert);
    mbedtls_pk_free(&d->key);
    delete d;
}

QSharedPointer<TlsConfig> TlsConfig::createServer(const QByteArray &certPem, const QByteArray &keyPem,
                                                  bool requireClientCert)
{
    return create(MBEDTLS_SSL_IS_SERVER, certPem, keyPem, requireClientCert);
}

QSharedPointer<TlsConfig> TlsConfig::createClient(const QByteArray &certPem, const QByteArray &keyPem)
{
    return create(MBEDTLS_SSL_IS_CLIENT, certPem, keyPem, true);
}

QSharedPointer<TlsConfig> TlsConfig::create(int endpoint, const QByteArray &certPem,
                                            const QByteArray &keyPem, bool requirePeerCert)
{
    QSharedPointer<TlsConfig> none;
    if (!TlsRandom::ready()) {
        qWarning() << "TLS: no random generator, https is not possible";
        return none;
    }

    QSharedPointer<TlsConfig> config(new TlsConfig);
    TlsConfigPrivate *d = config->d;
    d->requirePeerCert = requirePeerCert;

    int ret = mbedtls_ssl_config_defaults(&d->conf, endpoint, MBEDTLS_SSL_TRANSPORT_STREAM,
                                          MBEDTLS_SSL_PRESET_DEFAULT);
    if (ret != 0) {
        qWarning() << "TLS: mbedtls_ssl_config_defaults failed:" << TlsRandom::errorString(ret);
        return none;
    }
    // A LocalSend device's identity over https is the hash of its certificate,
    // so a server asks every client for it, like the official app. OPTIONAL,
    // not REQUIRED: REQUIRED fails without a CA chain, and there is none (all
    // LocalSend certificates are self-signed). TlsSession checks the peer's
    // certificate itself after the handshake, and rejects a peer without one
    // if required.
    mbedtls_ssl_conf_authmode(&d->conf, MBEDTLS_SSL_VERIFY_OPTIONAL);
    mbedtls_ssl_conf_min_tls_version(&d->conf, MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_max_tls_version(&d->conf, MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_rng(&d->conf, TlsRandom::random, TlsRandom::context());

    if (endpoint == MBEDTLS_SSL_IS_CLIENT && certPem.isEmpty() && keyPem.isEmpty())
        return config;

    const QByteArray cert = pemBuffer(certPem);
    ret = mbedtls_x509_crt_parse(&d->cert, reinterpret_cast<const unsigned char *>(cert.constData()),
                                     size_t(cert.size()));
    if (ret != 0) {
        qWarning() << "TLS: cannot read our certificate:" << TlsRandom::errorString(ret);
        return none;
    }
    // ClientIdentity wrote a PKCS#1 "BEGIN RSA PRIVATE KEY" without a password.
    const QByteArray key = pemBuffer(keyPem);
    ret = mbedtls_pk_parse_key(&d->key, reinterpret_cast<const unsigned char *>(key.constData()),
                               size_t(key.size()), 0, 0, TlsRandom::random, TlsRandom::context());
    if (ret != 0) {
        qWarning() << "TLS: cannot read our private key:" << TlsRandom::errorString(ret);
        return none;
    }

    ret = mbedtls_ssl_conf_own_cert(&d->conf, &d->cert, &d->key);
    if (ret != 0) {
        qWarning() << "TLS: mbedtls_ssl_conf_own_cert failed:" << TlsRandom::errorString(ret);
        return none;
    }
    return config;
}

struct TlsSessionPrivate
{
    QSharedPointer<TlsConfig> config;
    mbedtls_ssl_context ssl;
    QByteArray in;    // received ciphertext; mbedTLS has read up to inPos
    int inPos;
    QByteArray out;   // ciphertext for the socket
    bool setupOk;
    bool handshakeDone;
    bool failed;
    bool certificateRejected;
    bool peerClosed;
    QString error;
    QString expectedFingerprint; // uppercase; empty: not pinned
    QString peerFingerprint;
    bool requirePeerCert; // from the config, which only TlsSession may read

    void fail(const char *what, int code)
    {
        failed = true;
        error = QString::fromLatin1("%1: %2").arg(QLatin1String(what)).arg(TlsRandom::errorString(code));
    }

    void rejectCertificate(unsigned char alert, const QString &why)
    {
        mbedtls_ssl_send_alert_message(&ssl, MBEDTLS_SSL_ALERT_LEVEL_FATAL, alert);
        failed = true;
        certificateRejected = true;
        error = why;
    }
};

extern "C" {

static int tlsSend(void *ctx, const unsigned char *buf, size_t len)
{
    TlsSessionPrivate *d = static_cast<TlsSessionPrivate *>(ctx);
    d->out.append(reinterpret_cast<const char *>(buf), int(len));
    return int(len);
}

static int tlsRecv(void *ctx, unsigned char *buf, size_t len)
{
    TlsSessionPrivate *d = static_cast<TlsSessionPrivate *>(ctx);
    const int available = d->in.size() - d->inPos;
    if (available <= 0)
        return MBEDTLS_ERR_SSL_WANT_READ;
    const int n = qMin(available, int(len));
    memcpy(buf, d->in.constData() + d->inPos, size_t(n));
    d->inPos += n;
    return n;
}

} // extern "C"

// The official app (crypto/cert.rs, verify_cert_from_der) accepts a peer's
// certificate if it is in its validity period and correctly self-signed.
static QString certificateProblem(const mbedtls_x509_crt *crt)
{
    // sig_md, sig_pk, sig_opts and sig are private in mbedTLS 3 (no getters);
    // MBEDTLS_PRIVATE() is its own way of reaching them.
    if (mbedtls_x509_time_is_past(&crt->valid_to))
        return QLatin1String("certificate expired");
    if (mbedtls_x509_time_is_future(&crt->valid_from))
        return QLatin1String("certificate not yet valid");
    const mbedtls_md_info_t *md = mbedtls_md_info_from_type(crt->MBEDTLS_PRIVATE(sig_md));
    unsigned char hash[MBEDTLS_MD_MAX_SIZE];
    if (!md || mbedtls_md(md, crt->tbs.p, crt->tbs.len, hash) != 0)
        return QLatin1String("unsupported signature hash");
    const int ret = mbedtls_pk_verify_ext(crt->MBEDTLS_PRIVATE(sig_pk), crt->MBEDTLS_PRIVATE(sig_opts),
                                          const_cast<mbedtls_pk_context *>(&crt->pk),
                                          crt->MBEDTLS_PRIVATE(sig_md), hash, mbedtls_md_get_size(md),
                                          crt->MBEDTLS_PRIVATE(sig).p, crt->MBEDTLS_PRIVATE(sig).len);
    if (ret != 0)
        return QLatin1String("bad self-signature: ") + TlsRandom::errorString(ret);
    return QString();
}

// Right after the handshake: take the peer's certificate fingerprint, or
// refuse the connection with an alert (no certificate while one is required,
// an invalid one, or not the pinned one).
static bool checkPeer(TlsSessionPrivate *d)
{
    const mbedtls_x509_crt *crt = mbedtls_ssl_get_peer_cert(&d->ssl);
    if (!crt) {
        if (!d->requirePeerCert)
            return true;
        d->rejectCertificate(MBEDTLS_SSL_ALERT_MSG_CERT_REQUIRED,
                             QLatin1String("peer sent no certificate"));
        return false;
    }
    const QString problem = certificateProblem(crt);
    if (!problem.isEmpty()) {
        d->rejectCertificate(MBEDTLS_SSL_ALERT_MSG_BAD_CERT,
                             QLatin1String("peer certificate rejected: ") + problem);
        return false;
    }
    const QString fingerprint = Verification::fingerprintOfDer(
                QByteArray(reinterpret_cast<const char *>(crt->raw.p), int(crt->raw.len)));
    if (!d->expectedFingerprint.isEmpty() && fingerprint != d->expectedFingerprint) {
        d->rejectCertificate(MBEDTLS_SSL_ALERT_MSG_BAD_CERT,
                             QString::fromLatin1("certificate fingerprint mismatch: expected %1, got %2")
                             .arg(d->expectedFingerprint, fingerprint));
        return false;
    }
    d->peerFingerprint = fingerprint;
    return true;
}

TlsSession::TlsSession(const QSharedPointer<TlsConfig> &config)
    : d(new TlsSessionPrivate)
{
    d->config = config;
    d->inPos = 0;
    d->setupOk = false;
    d->handshakeDone = false;
    d->failed = false;
    d->certificateRejected = false;
    d->peerClosed = false;
    d->requirePeerCert = config->d->requirePeerCert;
    mbedtls_ssl_init(&d->ssl);
    int ret = mbedtls_ssl_setup(&d->ssl, &config->d->conf);
    if (ret != 0) {
        d->fail("mbedtls_ssl_setup", ret); // usually out of memory
        return;
    }
    // No server name: peers are IP addresses, which must not go into SNI. A
    // client has to say so, or mbedTLS takes it for a forgotten check. (Does
    // nothing on a server.)
    ret = mbedtls_ssl_set_hostname(&d->ssl, 0);
    if (ret != 0) {
        d->fail("mbedtls_ssl_set_hostname", ret);
        return;
    }
    d->setupOk = true;
    mbedtls_ssl_set_bio(&d->ssl, d, tlsSend, tlsRecv, 0);
}

TlsSession::~TlsSession()
{
    mbedtls_ssl_free(&d->ssl);
    delete d;
}

void TlsSession::setExpectedFingerprint(const QString &fingerprint)
{
    d->expectedFingerprint = fingerprint.toUpper();
}

QByteArray TlsSession::feed(const QByteArray &ciphertext)
{
    QByteArray plain;
    if (d->failed || d->peerClosed)
        return plain;
    if (d->inPos >= d->in.size()) {
        d->in = ciphertext; // the usual case: everything was consumed, no copy
        d->inPos = 0;
    } else {
        d->in.append(ciphertext);
    }

    if (!d->handshakeDone) {
        const int ret = mbedtls_ssl_handshake(&d->ssl);
        if (ret == 0) {
            if (!checkPeer(d))
                return plain;
            d->handshakeDone = true;
        } else if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) {
            d->fail("handshake", ret);
            return plain;
        }
    }

    while (d->handshakeDone) {
        const int old = plain.size();
        plain.resize(old + kReadChunk);
        const int ret = mbedtls_ssl_read(&d->ssl, reinterpret_cast<unsigned char *>(plain.data() + old),
                                         size_t(kReadChunk));
        plain.resize(old + qMax(ret, 0));
        if (ret > 0)
            continue;
        if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE)
            break;
        if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || ret == 0) {
            d->peerClosed = true;
            break;
        }
        d->fail("read", ret);
        break;
    }

    // Keep only what mbedTLS has not read yet.
    if (d->inPos >= d->in.size()) {
        d->in.clear();
        d->inPos = 0;
    } else if (d->inPos > 0) {
        d->in.remove(0, d->inPos);
        d->inPos = 0;
    }
    return plain;
}

QByteArray TlsSession::takeOutgoing()
{
    QByteArray o = d->out;
    d->out.clear();
    return o;
}

QByteArray TlsSession::encrypt(const QByteArray &plaintext)
{
    if (!d->handshakeDone || d->failed)
        return QByteArray();
    int pos = 0;
    while (pos < plaintext.size()) {
        // Writes at most one record (MBEDTLS_SSL_OUT_CONTENT_LEN) per call.
        const int ret = mbedtls_ssl_write(&d->ssl,
                                          reinterpret_cast<const unsigned char *>(plaintext.constData() + pos),
                                          size_t(plaintext.size() - pos));
        // tlsSend() never blocks, so anything else (WANT_* included) is an error.
        if (ret <= 0) {
            d->fail("write", ret);
            break;
        }
        pos += ret;
    }
    return takeOutgoing();
}

QByteArray TlsSession::closeNotify()
{
    if (d->handshakeDone && !d->failed)
        mbedtls_ssl_close_notify(&d->ssl);
    return takeOutgoing();
}

bool TlsSession::handshakeDone() const { return d->handshakeDone; }
bool TlsSession::failed() const { return d->failed; }
bool TlsSession::certificateRejected() const { return d->certificateRejected; }
bool TlsSession::peerClosed() const { return d->peerClosed; }
QString TlsSession::errorString() const { return d->error; }
QString TlsSession::peerFingerprint() const { return d->peerFingerprint; }

QString TlsSession::version() const
{
    return d->setupOk ? QString::fromLatin1(mbedtls_ssl_get_version(&d->ssl)) : QString();
}

QString TlsSession::ciphersuite() const
{
    return d->setupOk ? QString::fromLatin1(mbedtls_ssl_get_ciphersuite(&d->ssl)) : QString();
}
