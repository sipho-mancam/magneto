#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QThread>
#include <QtGlobal>
#include <atomic>

namespace magneto {

class AudioChunkWriter : public QObject {
    Q_OBJECT
public:
    explicit AudioChunkWriter(const QString& directory, QObject* parent = nullptr);
    ~AudioChunkWriter() override;
    void beginStream(int sampleRate, int channels);
    void append(const QByteArray& pcm);
    void finishStream();
    bool throttled() const;

signals:
    void errorOccurred(const QString& error);
    void bufferAvailable();

private:
    bool writeChunk(const QByteArray& pcm, QString& path, QString& error);
    void reportError(const QString& error);

    QThread m_thread;
    QObject* m_worker;
    std::atomic<qsizetype> m_queuedBytes{0};
    std::atomic<qsizetype> m_queuedChunks{0};
    QString m_directory;
    QString m_sessionId;
    QByteArray m_partialFrame;
    quint64 m_chunkNumber = 0;
    int m_sampleRate = 0;
    int m_channels = 0;
};

} // namespace magneto
