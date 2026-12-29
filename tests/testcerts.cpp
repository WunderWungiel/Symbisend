// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "testcerts.h"

#include <QDebug>

#include "tlsrandom.h"

extern "C" {
#include "mbedtls/ecp.h"
#include "mbedtls/pk.h"
#include "mbedtls/rsa.h"
#include "mbedtls/sha256.h"
#include "mbedtls/x509_crt.h"
}

static int makeKey(mbedtls_pk_context *key, TestKey type)
{
    int ret = mbedtls_pk_setup(key, mbedtls_pk_info_from_type(type == RsaKey ? MBEDTLS_PK_RSA
                                                                             : MBEDTLS_PK_ECKEY));
    if (ret != 0)
        return ret;
    if (type == RsaKey)
        return mbedtls_rsa_gen_key(mbedtls_pk_rsa(*key), TlsRandom::random, TlsRandom::context(),
                                   2048, 65537);
    return mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(*key),
                               TlsRandom::random, TlsRandom::context());
}

// Not Verification::fingerprintOfDer(), which is part of what is tested.
static QString fingerprintOfPem(QByteArray pem)
{
    pem.replace("-----BEGIN CERTIFICATE-----", "").replace("-----END CERTIFICATE-----", "");
    const QByteArray der = QByteArray::fromBase64(pem);
    QByteArray hash(32, '\0');
    mbedtls_sha256(reinterpret_cast<const unsigned char *>(der.constData()), size_t(der.size()),
                   reinterpret_cast<unsigned char *>(hash.data()), 0);
    return QString::fromLatin1(hash.toHex().toUpper());
}

TestCert makeTestCert(TestKey type, const char *from, const char *to)
{
    TestCert result;
    mbedtls_pk_context key;
    mbedtls_x509write_cert crt;
    mbedtls_pk_init(&key);
    mbedtls_x509write_crt_init(&crt);
    QByteArray keyBuf(8192, '\0');
    QByteArray certBuf(8192, '\0');
    unsigned char serial[1] = { 1 };

    int ret = makeKey(&key, type);
    if (ret == 0)
        ret = mbedtls_pk_write_key_pem(&key, reinterpret_cast<unsigned char *>(keyBuf.data()),
                                       size_t(keyBuf.size()));
    mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&crt, &key);
    mbedtls_x509write_crt_set_issuer_key(&crt, &key);
    if (ret == 0)
        ret = mbedtls_x509write_crt_set_subject_name(&crt, "CN=Test");
    if (ret == 0)
        ret = mbedtls_x509write_crt_set_issuer_name(&crt, "CN=Test");
    if (ret == 0)
        ret = mbedtls_x509write_crt_set_serial_raw(&crt, serial, sizeof(serial));
    if (ret == 0)
        ret = mbedtls_x509write_crt_set_validity(&crt, from, to);
    if (ret == 0)
        ret = mbedtls_x509write_crt_set_subject_key_identifier(&crt);
    if (ret == 0)
        ret = mbedtls_x509write_crt_pem(&crt, reinterpret_cast<unsigned char *>(certBuf.data()),
                                        size_t(certBuf.size()), TlsRandom::random, TlsRandom::context());
    if (ret == 0) {
        result.keyPem = QByteArray(keyBuf.constData());
        result.certPem = QByteArray(certBuf.constData());
        result.fingerprint = fingerprintOfPem(result.certPem);
    } else {
        qWarning() << "makeTestCert:" << TlsRandom::errorString(ret);
    }
    mbedtls_x509write_crt_free(&crt);
    mbedtls_pk_free(&key);
    return result;
}
