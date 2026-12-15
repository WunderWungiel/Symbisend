// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef SENDER_H
#define SENDER_H

#include <QObject>
#include <QDateTime>
#include <QList>
#include <QNetworkAccessManager>
#include <QStringList>
#include <QTimer>

#include "peermodel.h"
#include "selectionmodel.h"

class QNetworkReply;
class QSslError;
class DeviceInfo;
class Discovery;
class FavoritesModel;
class NetworkManager;
class QFile;
class Settings;
class Sha256Hash;

// Sends the selection to one peer (LocalSend v2 upload API):
//  0. With settings.createChecksums: hash every file (in small steps, the UI
//     stays usable), so that the offer can name their sha256.
//  1. POST /prepare-upload with the file list. The receiver answers once its
//     user accepted (or at once with quick save): a session id and a token
//     per accepted file, 204 (nothing to transfer, e.g. a text message),
//     401 (PIN), 403 (declined), 409 (busy), ...
//  2. POST /upload for every accepted file, one after another, streamed from
//     disk.
//     A file that fails is marked as failed and the next one goes on, as in
//     the official app: the transfer ends in "finishedWithErrors". A 422 from
//     the receiver (checksum mismatch) is retried first, 3 uploads in all.
//  3. POST /cancel when the user cancels or the receiver stops responding. The
//     receiver can cancel too, with a /cancel to our server: onCancelReceived().
// One transfer at a time. See docs/qml-api.md.
class Sender : public QObject
{
    Q_OBJECT
    // "idle", "connecting" (sendToAddress(), sendToFavorite(): finding out who
    // is there),
    // "hashing" (settings.createChecksums; progress runs over all the files),
    // "waiting" (for the receiver to accept), "pin" (receiver wants a PIN:
    // submitPin()), "sending", "finished", "finishedWithErrors" (some accepted
    // files were not sent: errorText lists them), "declined", "failed", "cancelled"
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    // connecting, hashing, waiting, pin or sending
    Q_PROPERTY(bool busy READ isBusy NOTIFY stateChanged)
    Q_PROPERTY(QString peerAlias READ peerAlias NOTIFY stateChanged)
    // Why it failed / was declined; also "Wrong PIN" in state "pin".
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged)
    // State "cancelled": "sender" (we did) or "receiver"; empty otherwise.
    Q_PROPERTY(QString cancelledBy READ cancelledBy NOTIFY stateChanged)
    // Accepted files (a declined part of the selection is not counted);
    // while hashing, all the files.
    Q_PROPERTY(int fileCount READ fileCount NOTIFY stateChanged)
    // Accepted files that were sent.
    Q_PROPERTY(int filesDone READ filesDone NOTIFY progressChanged)
    // 1-based index of the file being uploaded (while hashing: being hashed),
    // 0 before the first one.
    Q_PROPERTY(int fileIndex READ fileIndex NOTIFY progressChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY progressChanged)
    // Bytes of the accepted files; qreal for sizes over 2 GB.
    Q_PROPERTY(qreal bytesSent READ bytesSent NOTIFY progressChanged)
    Q_PROPERTY(qreal bytesTotal READ bytesTotal NOTIFY progressChanged)
    // 0..1 over all accepted files.
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged)
    // Estimated seconds left, updated every second while sending; -1 unknown.
    Q_PROPERTY(int remainingSeconds READ remainingSeconds NOTIFY progressChanged)

public:
    // MIME type from the file name's extension, "application/octet-stream"
    // if unknown.
    static QString mimeType(const QString &fileName);
    // title, then the first few of lines ("a.jpg: why"), one per line.
    static QString failureText(const QString &title, const QStringList &lines);

    Sender(DeviceInfo *device, PeerModel *peers, FavoritesModel *favorites,
           SelectionModel *selection, NetworkManager *network, Discovery *discovery,
           Settings *settings, QObject *parent = 0);
    ~Sender();

    QString state() const { return m_state; }
    bool isBusy() const;
    QString peerAlias() const { return m_peer.alias; }
    QString errorText() const { return m_errorText; }
    QString cancelledBy() const { return m_cancelledBy; }
    int fileCount() const;
    int filesDone() const;
    int fileIndex() const;
    QString fileName() const;
    qreal bytesSent() const { return qreal(m_bytesDone + m_currentSent); }
    qreal bytesTotal() const { return qreal(m_bytesTotal); }
    qreal progress() const;
    int remainingSeconds() const { return m_remainingSeconds; }

    // Starts sending the current selection to the peer. Returns false (with
    // errorText set and state "failed") if that is not possible right now:
    // already busy, nothing selected, offline or unknown peer.
    Q_INVOKABLE bool send(const QString &fingerprint);
    // The same for a device that was not found, by its IP address on the
    // default port. False as above; a device that isn't there is reported
    // later, as state "failed".
    Q_INVOKABLE bool sendToAddress(const QString &ip);
    // The same for a favourite, at its stored address and port, verifying
    // that the device there still has the favourite's saved fingerprint.
    Q_INVOKABLE bool sendToFavorite(const QString &fingerprint);
    // State "pin": asks again with this PIN.
    Q_INVOKABLE void submitPin(const QString &pin);
    // Stops the transfer (and tells the receiver, if it accepted already).
    Q_INVOKABLE void cancel();

public slots:
    // A /cancel reached our server for a session that isn't one we receive
    // (Receiver::cancelReceived()). Ours if it comes from the receiver of the
    // transfer we are sending, as in the official app.
    void onCancelReceived(const QString &ip, const QString &sessionId);

signals:
    void stateChanged();
    void progressChanged();

private slots:
    void onPrepareFinished();
    void onLatePrepareFinished();
    void onUploadProgress(qint64 sent, qint64 total);
    void onUploadFinished();
    void onSslErrors(QNetworkReply *reply, const QList<QSslError> &errors);
    void hashStep();
    void onTick();
    void onOnlineChanged();
    void onLookUpFinished(quint32 lookupId, const QString &ip, const QString &fingerprint, const QString &error);

private:
    QString certificateError() const;
    void keepLatePrepareAnswer();
    void cancelLateSession(QNetworkReply *reply);

    enum FileStatus { Queued, Done, Failed };
    struct OutFile {
        QString id;
        QString fileName;   // relative path for folder contents
        QString path;       // empty for text
        QString text;
        qint64 size;
        QString sha256;     // lowercase hex, empty if not calculated
        QString token;      // from prepare-upload
        FileStatus status;  // only used in m_queue
        int attempts;       // uploads started, only used in m_queue
        bool unreadable;    // couldn't be opened: failed, whatever the answer
        QString error;      // why it failed
    };

    void reset();
    bool start(const QString &fingerprint);
    // Asks who is at this address (port 0 = default), then start(). name is
    // peerAlias meanwhile. A non-empty expectedFingerprint must be the device
    // that answers (a favourite's saved identity).
    bool lookUpAndSend(const QString &ip, int port, const QString &name,
                       const QString &expectedFingerprint);
    QUrl url(const QString &route) const;
    void postPrepare();
    void startNextUpload();
    void postUpload(OutFile &f);
    void startHashing();
    void nextHash();
    void stopHashing();
    void fileFailed(const QString &error);
    void failRemaining(const QString &error);
    void finishUploads();
    void finish(const QString &state, const QString &error = QString());
    // finish("cancelled"), by "sender" or "receiver".
    void finishCancelled(const char *by, const QString &error = QString());
    void setState(const QString &state, const QString &error = QString());
    void sendCancel();
    void dropReply();
    static QString isoTime(const QDateTime &t);

    DeviceInfo *m_device;
    PeerModel *m_peers;
    FavoritesModel *m_favorites;
    SelectionModel *m_selection;
    NetworkManager *m_network;
    Discovery *m_discovery;
    Settings *m_settings;
    QNetworkAccessManager *m_nam;

    QString m_state;
    QString m_errorText;
    QString m_cancelledBy;
    quint32 m_lookUpId;    // state "connecting": the lookup we are waiting for
    Peer m_peer;
    QList<OutFile> m_files;   // everything offered
    QList<OutFile> m_queue;   // the accepted ones
    QString m_pin;
    bool m_pinSent;
    // The receiver's certificate wasn't the one of the device we found.
    bool m_certRejected;
    QString m_sessionId;
    QNetworkReply *m_reply;   // the one request in flight (owns the upload's QFile)
    int m_current;            // index into m_queue, -1 before the first
    // Also used by "hashing", over m_files.
    qint64 m_bytesTotal;
    qint64 m_bytesDone;       // completed files
    qint64 m_currentSent;     // of the current file
    QTimer m_hashTimer;       // hashStep(), as often as the event loop allows
    int m_hashIndex;          // index into m_files
    QFile *m_hashFile;        // the file being hashed
    Sha256Hash *m_hash;
    QDateTime m_hashSince;
    QDateTime m_sendingSince;
    QDateTime m_lastActivity; // last upload progress (stall detection)
    int m_remainingSeconds;
    QTimer m_tick;
};

#endif // SENDER_H
