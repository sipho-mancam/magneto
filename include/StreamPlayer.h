#pragma once

#include "miniaudio.h"
#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

namespace magneto {

class StreamPlayer : public QObject {
    Q_OBJECT
public:
    explicit StreamPlayer(QObject* parent = nullptr);
    ~StreamPlayer() override;
    bool initialize(int sampleRate, int channels, ma_context* context, const ma_device_id& deviceId);
    bool append(const QByteArray& pcm);
    bool finishInput();
    void stop();
    bool active() const { return m_started; }

signals:
    void activeChanged(bool active);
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
    int m_bytesPerFrame = 0;
    int m_drainDelayMs = 200;
    QByteArray m_pending;
    qsizetype m_pendingOffset = 0;
    QTimer m_timer;
    QElapsedTimer m_drainTimer;
};

} // namespace magneto
