#pragma once

#include "miniaudio.h"
#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QQueue>
#include <QString>
#include <QTimer>
#include <atomic>

namespace magneto {

class StreamPlayer : public QObject {
    Q_OBJECT
public:
    explicit StreamPlayer(QObject* parent = nullptr);
    ~StreamPlayer() override;
    bool initialize(int sampleRate, int channels, ma_context* context, const ma_device_id& deviceId);
    bool beginSegment(const QString& text);
    bool append(const QByteArray& pcm);
    bool endSegment();
    bool finishInput();
    int discardIncompleteFrame();
    void resumeInput();
    void stop();
    bool active() const { return m_started; }
    bool throttled() const { return m_throttled; }

signals:
    void activeChanged(bool active);
    void segmentStarted(const QString& text);
    void bufferAvailable();
    void drained();
    void errorOccurred(const QString& error);

private:
    void pump();
    bool startDevice();
    static void audioCallback(ma_device* device, void* output, const void* input,
                              ma_uint32 frames);

    ma_device m_device{};
    ma_pcm_rb m_ring{};
    bool m_ringInitialized = false;
    bool m_deviceInitialized = false;
    bool m_started = false;
    bool m_inputFinished = false;
    bool m_throttled = false;
    int m_bytesPerFrame = 0;
    int m_drainDelayMs = 200;
    QByteArray m_pending;
    qsizetype m_pendingOffset = 0;
    struct Segment {
        quint64 startFrame;
        QString text;
    };
    QQueue<Segment> m_segments;
    quint64 m_totalBytes = 0;
    std::atomic<quint64> m_playedFrames{0};
    QTimer m_timer;
    QElapsedTimer m_drainTimer;
};

} // namespace magneto
