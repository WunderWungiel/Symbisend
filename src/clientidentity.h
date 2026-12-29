// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef CLIENTIDENTITY_H
#define CLIENTIDENTITY_H

#include <QByteArray>
#include <QString>

// Our TLS certificate, for both what we send (HttpClient) and our server.
//
// The official LocalSend server (Rust, rustls) requires mutual TLS: a client
// without a certificate is rejected with the alert "certificate_required". The
// certificate is also our identity: the server accepts a /register only if
// info.fingerprint equals the SHA-256 of the client certificate (DER,
// uppercase hex), and reports that hash for /prepare-upload.
//
// install() loads the certificate and key from QSettings, creating them on
// first use (RSA-2048, self-signed, CN "LocalSend User", like the official
// app; this takes a few seconds on a phone). The pair is made and checked with
// mbedTLS; a stored one that works is never replaced, as others know us by it.
namespace ClientIdentity {
    // Returns the certificate's fingerprint, or an empty string if there is
    // no certificate (then HTTPS peers running the Rust server reject us).
    QString install();
    // The stored certificate and private key (PEM) for our own TLS
    // (src/tlssession.h), so peers see the certificate our fingerprint is the
    // hash of. False if there is none.
    bool identity(QByteArray *certPem, QByteArray *keyPem);
}

#endif // CLIENTIDENTITY_H
