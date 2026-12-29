// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

#include "httpbody.h"

static const int kMaxChunkSizeLine = 1024;
static const int kMaxTrailerLine = 16 * 1024;

HttpBodyReader::HttpBodyReader()
    : m_chunked(false), m_chunkState(ChunkSize), m_remaining(0)
{
}

void HttpBodyReader::startLength(qint64 length)
{
    m_chunked = false;
    m_remaining = length;
}

void HttpBodyReader::startChunked()
{
    m_chunked = true;
    m_chunkState = ChunkSize;
    m_remaining = 0;
}

// As much as there is, but not more than m_remaining.
void HttpBodyReader::takeData(QByteArray *buffer, QByteArray *piece)
{
    if (buffer->size() <= m_remaining) {
        *piece = *buffer; // the usual case: no copy
        buffer->clear();
    } else {
        *piece = buffer->left(int(m_remaining));
        buffer->remove(0, piece->size());
    }
    m_remaining -= piece->size();
}

bool HttpBodyReader::take(QByteArray *buffer, QByteArray *piece, bool *complete)
{
    piece->clear();
    *complete = false;
    if (!m_chunked) {
        if (m_remaining > 0 && !buffer->isEmpty())
            takeData(buffer, piece);
        *complete = m_remaining == 0;
        return true;
    }

    for (;;) {
        switch (m_chunkState) {
        case ChunkSize: {
            const int eol = buffer->indexOf("\r\n");
            if (eol < 0)
                return buffer->size() <= kMaxChunkSizeLine;
            QByteArray line = buffer->left(eol);
            buffer->remove(0, eol + 2);
            const int ext = line.indexOf(';');
            if (ext >= 0)
                line.truncate(ext);
            bool ok = false;
            const qint64 size = line.trimmed().toLongLong(&ok, 16);
            if (!ok || size < 0)
                return false;
            if (size == 0) {
                m_chunkState = Trailer;
            } else {
                m_remaining = size;
                m_chunkState = ChunkData;
            }
            break;
        }
        case ChunkData:
            if (buffer->isEmpty())
                return true;
            takeData(buffer, piece);
            if (m_remaining == 0)
                m_chunkState = ChunkDataEnd;
            return true;
        case ChunkDataEnd:
            if (buffer->size() < 2)
                return true;
            if (!buffer->startsWith("\r\n"))
                return false;
            buffer->remove(0, 2);
            m_chunkState = ChunkSize;
            break;
        case Trailer: {
            const int eol = buffer->indexOf("\r\n");
            if (eol < 0)
                return buffer->size() <= kMaxTrailerLine;
            buffer->remove(0, eol + 2);
            if (eol == 0) {
                *complete = true;
                return true;
            }
            break;
        }
        }
    }
}
