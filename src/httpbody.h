// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef HTTPBODY_H
#define HTTPBODY_H

#include <QByteArray>

// Decodes an HTTP/1.1 body as it arrives, for HttpServer (requests) and
// HttpClient (answers): one of a known length, or a chunked one.
class HttpBodyReader
{
public:
    HttpBodyReader(); // like startLength(0)

    void startLength(qint64 length);
    void startChunked();

    // Takes the next piece of body data out of *buffer (possibly empty: more
    // data needed). *complete once the whole body was taken; what is left in
    // the buffer then is not part of it. False if the chunked framing is broken.
    bool take(QByteArray *buffer, QByteArray *piece, bool *complete);

private:
    enum ChunkState { ChunkSize, ChunkData, ChunkDataEnd, Trailer };

    void takeData(QByteArray *buffer, QByteArray *piece);

    bool m_chunked;
    ChunkState m_chunkState;
    qint64 m_remaining; // body bytes left, or of the current chunk
};

#endif // HTTPBODY_H
