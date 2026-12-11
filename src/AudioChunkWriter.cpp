#include "AudioChunkWriter.h"
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QSaveFile>
#include <QUuid>
#include <limits>
#include <spdlog/spdlog.h>

namespace magneto {
namespace {
constexpr qsizetype highWaterBytes = 12 * 1024 * 1024;
constexpr qsizetype lowWaterBytes = 6 * 1024 * 1024;
constexpr qsizetype highWaterChunks = 256;
constexpr qsizetype lowWaterChunks = 128;
}

AudioChunkWriter::AudioChunkWriter(const QString& directory, QObject* parent)
    : QObject(parent), m_worker(new QObject), m_directory(QDir(directory).absolutePath()),
      m_sessionId(QDateTime::currentDateTimeUtc().toString("yyyyMMdd'T'HHmmsszzz'Z'")
                  + "-" + QUuid::createUuid().toString(QUuid::WithoutBraces)) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread.start();
}

AudioChunkWriter::~AudioChunkWriter() {
    finishStream();
    QMetaObject::invokeMethod(m_worker, []() {}, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}

void AudioChunkWriter::beginStream(int sampleRate, int channels) {
    if (!QMetaObject::invokeMethod(m_worker, [this, sampleRate, channels]() {
            m_sampleRate = sampleRate;
            m_channels = channels;
            m_partialFrame.clear();
        }, Qt::QueuedConnection))
        reportError("Cannot queue audio chunk stream format.");
}

void AudioChunkWriter::append(const QByteArray& pcm) {
    m_queuedBytes.fetch_add(pcm.size(), std::memory_order_relaxed);
    m_queuedChunks.fetch_add(1, std::memory_order_relaxed);
    if (!QMetaObject::invokeMethod(m_worker, [this, pcm]() {
            QString path;
            QString error;
            if (!writeChunk(pcm, path, error))
                reportError(error);
            else if (!path.isEmpty())
                spdlog::info("Saved audio chunk: {}", path.toStdString());
            const qsizetype previous = m_queuedBytes.fetch_sub(pcm.size(), std::memory_order_relaxed);
            const qsizetype chunks = m_queuedChunks.fetch_sub(1, std::memory_order_relaxed);
            if ((previous > lowWaterBytes && previous - pcm.size() <= lowWaterBytes) ||
                (chunks > lowWaterChunks && chunks - 1 <= lowWaterChunks))
                emit bufferAvailable();
        }, Qt::QueuedConnection)) {
        m_queuedBytes.fetch_sub(pcm.size(), std::memory_order_relaxed);
        m_queuedChunks.fetch_sub(1, std::memory_order_relaxed);
        reportError("Cannot queue audio chunk for saving.");
    }
}

bool AudioChunkWriter::throttled() const {
    return m_queuedBytes.load(std::memory_order_relaxed) >= highWaterBytes ||
           m_queuedChunks.load(std::memory_order_relaxed) >= highWaterChunks;
}

void AudioChunkWriter::reportError(const QString& error) {
    spdlog::error("Audio chunk recording: {}", error.toStdString());
    emit errorOccurred(error);
}

bool AudioChunkWriter::writeChunk(const QByteArray& pcm, QString& path, QString& error) {
    path.clear();
    error.clear();
    if (m_sampleRate < 8000 || m_sampleRate > 192000 || m_channels < 1 || m_channels > 2) {
        error = "Cannot save audio chunk with an invalid format.";
        return false;
    }

    ++m_chunkNumber;
    QByteArray data = pcm;
    if (!m_partialFrame.isEmpty())
        data.prepend(m_partialFrame);
    const int frameBytes = m_channels * 2;
    const qsizetype completeBytes = data.size() - data.size() % frameBytes;
    m_partialFrame = data.mid(completeBytes);
    if (!completeBytes)
        return true;
    if (static_cast<quint64>(completeBytes) > std::numeric_limits<quint32>::max() - 36) {
        error = "Audio chunk is too large for a WAV file.";
        return false;
    }
    if (!QDir().mkpath(m_directory)) {
        error = "Cannot create audio chunk directory: " + m_directory;
        return false;
    }

    path = QDir(m_directory).filePath(
        m_sessionId + "-" + QString::number(m_chunkNumber).rightJustified(10, '0') + ".wav");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = "Cannot open audio chunk file " + path + ": " + file.errorString();
        return false;
    }
    if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        error = "Cannot restrict audio chunk file permissions for " + path + ": " + file.errorString();
        return false;
    }
    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream.writeRawData("RIFF", 4);
    stream << static_cast<quint32>(36 + completeBytes);
    stream.writeRawData("WAVEfmt ", 8);
    stream << quint32(16) << quint16(1) << static_cast<quint16>(m_channels)
           << static_cast<quint32>(m_sampleRate)
           << static_cast<quint32>(m_sampleRate * frameBytes)
           << static_cast<quint16>(frameBytes) << quint16(16);
    stream.writeRawData("data", 4);
    stream << static_cast<quint32>(completeBytes);
    if (stream.status() != QDataStream::Ok || file.write(data.constData(), completeBytes) != completeBytes) {
        error = "Cannot write audio chunk file " + path + ": " + file.errorString();
        return false;
    }
    if (!file.commit()) {
        error = "Cannot save audio chunk file " + path + ": " + file.errorString();
        return false;
    }
    return true;
}

void AudioChunkWriter::finishStream() {
    if (!QMetaObject::invokeMethod(m_worker, [this]() {
            if (!m_partialFrame.isEmpty())
                spdlog::warn("Audio chunk recording ended with an incomplete PCM frame.");
            m_partialFrame.clear();
        }, Qt::QueuedConnection))
        reportError("Cannot finish audio chunk recording.");
}

} // namespace magneto
