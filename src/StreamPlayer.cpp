#include "StreamPlayer.h"
#include <QSysInfo>
#include <algorithm>
#include <cstring>
#include <limits>

namespace magneto {
namespace {
constexpr qsizetype highWaterBytes = 12 * 1024 * 1024;
constexpr qsizetype lowWaterBytes = 6 * 1024 * 1024;
}

StreamPlayer::StreamPlayer(QObject* parent) : QObject(parent) {
    m_timer.setInterval(20);
    connect(&m_timer, &QTimer::timeout, this, &StreamPlayer::pump);
}

StreamPlayer::~StreamPlayer() {
    stop();
}

bool StreamPlayer::initialize(int sampleRate, int channels, ma_context* context,
                              const ma_device_id& deviceId) {
    stop();
    if (!context || sampleRate < 8000 ||
        sampleRate > 192000 || channels < 1 || channels > 2 ||
        QSysInfo::ByteOrder != QSysInfo::LittleEndian) {
        emit errorOccurred("Cannot initialize the streamed audio format or context.");
        return false;
    }
    m_bytesPerFrame = channels * 2;
    if (ma_pcm_rb_init(ma_format_s16, static_cast<ma_uint32>(channels),
                       static_cast<ma_uint32>(sampleRate * 5), nullptr, nullptr, &m_ring) != MA_SUCCESS) {
        emit errorOccurred("Failed to allocate the streamed audio buffer.");
        return false;
    }
    m_ringInitialized = true;
    auto config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_s16;
    config.playback.channels = static_cast<ma_uint32>(channels);
    config.playback.pDeviceID = &deviceId;
    config.sampleRate = static_cast<ma_uint32>(sampleRate);
    config.dataCallback = &StreamPlayer::audioCallback;
    config.pUserData = this;
    if (ma_device_init(context, &config, &m_device) != MA_SUCCESS) {
        stop();
        emit errorOccurred("Failed to initialize the selected speech playback device.");
        return false;
    }
    m_deviceInitialized = true;
    m_drainDelayMs = 200;
    if (m_device.playback.internalSampleRate) {
        const auto frames = static_cast<quint64>(m_device.playback.internalPeriodSizeInFrames)
                          * m_device.playback.internalPeriods;
        const auto milliseconds = frames * 1000 / m_device.playback.internalSampleRate + 100;
        m_drainDelayMs = static_cast<int>(std::min<quint64>(
            std::numeric_limits<int>::max(), std::max<quint64>(200, milliseconds)));
    }
    return true;
}

bool StreamPlayer::beginSegment(const QString& text) {
    if (!m_deviceInitialized || m_inputFinished ||
        m_totalBytes % static_cast<quint64>(m_bytesPerFrame) != 0) {
        emit errorOccurred("Cannot start a speech segment without an aligned audio stream.");
        return false;
    }
    m_segments.enqueue({m_totalBytes / static_cast<quint64>(m_bytesPerFrame), text});
    return true;
}

bool StreamPlayer::append(const QByteArray& pcm) {
    if (!m_deviceInitialized || m_inputFinished) {
        emit errorOccurred("Received audio without an active speech stream.");
        return false;
    }
    if (m_pendingOffset) {
        m_pending.remove(0, m_pendingOffset);
        m_pendingOffset = 0;
    }
    m_pending += pcm;
    m_totalBytes += static_cast<quint64>(pcm.size());
    pump();
    if (m_pending.size() - m_pendingOffset >= highWaterBytes)
        m_throttled = true;
    return m_deviceInitialized;
}

bool StreamPlayer::endSegment() {
    if (!m_deviceInitialized || m_totalBytes % static_cast<quint64>(m_bytesPerFrame) != 0) {
        emit errorOccurred("Speech synthesis returned an incomplete audio frame.");
        return false;
    }
    return true;
}

bool StreamPlayer::finishInput() {
    if (!m_deviceInitialized || (m_pending.size() - m_pendingOffset) % m_bytesPerFrame != 0) {
        emit errorOccurred("Speech synthesis returned an incomplete audio frame.");
        return false;
    }
    m_inputFinished = true;
    pump();
    return m_deviceInitialized;
}

int StreamPlayer::discardIncompleteFrame() {
    if (!m_deviceInitialized) {
        emit errorOccurred("Cannot finish an inactive speech stream.");
        return 0;
    }
    const int remainder = static_cast<int>((m_pending.size() - m_pendingOffset) % m_bytesPerFrame);
    if (remainder) {
        m_pending.chop(remainder);
        m_totalBytes -= static_cast<quint64>(remainder);
    }
    return remainder;
}

void StreamPlayer::resumeInput() {
    m_inputFinished = false;
    m_drainTimer.invalidate();
}

bool StreamPlayer::startDevice() {
    m_started = true;
    emit activeChanged(true);
    if (ma_device_start(&m_device) != MA_SUCCESS) {
        stop();
        emit errorOccurred("Failed to start speech playback.");
        return false;
    }
    m_timer.start();
    return true;
}

void StreamPlayer::pump() {
    if (!m_ringInitialized)
        return;
    while (m_pending.size() - m_pendingOffset >= m_bytesPerFrame) {
        ma_uint32 frames = static_cast<ma_uint32>((m_pending.size() - m_pendingOffset) / m_bytesPerFrame);
        void* output = nullptr;
        if (ma_pcm_rb_acquire_write(&m_ring, &frames, &output) != MA_SUCCESS || frames == 0)
            break;
        const auto bytes = static_cast<qsizetype>(frames) * m_bytesPerFrame;
        std::memcpy(output, m_pending.constData() + m_pendingOffset, static_cast<std::size_t>(bytes));
        ma_pcm_rb_commit_write(&m_ring, frames);
        m_pendingOffset += bytes;
    }
    if (m_pendingOffset == m_pending.size()) {
        m_pending.clear();
        m_pendingOffset = 0;
    }
    if (!m_started && ma_pcm_rb_available_read(&m_ring) && !startDevice())
        return;
    const auto played = m_playedFrames.load(std::memory_order_relaxed);
    while (!m_segments.isEmpty() && m_segments.head().startFrame <= played &&
           m_segments.head().startFrame < m_totalBytes / static_cast<quint64>(m_bytesPerFrame)) {
        const QString text = m_segments.dequeue().text;
        emit segmentStarted(text);
    }
    if (m_throttled && m_pending.size() - m_pendingOffset <= lowWaterBytes) {
        m_throttled = false;
        emit bufferAvailable();
    }
    if (m_inputFinished && m_pending.isEmpty() && ma_pcm_rb_available_read(&m_ring) == 0) {
        if (!m_drainTimer.isValid())
            m_drainTimer.start();
        else if (m_drainTimer.elapsed() >= m_drainDelayMs) {
            stop();
            emit drained();
        }
    } else {
        m_drainTimer.invalidate();
    }
}

void StreamPlayer::stop() {
    m_timer.stop();
    if (m_deviceInitialized) {
        ma_device_uninit(&m_device);
        m_deviceInitialized = false;
    }
    if (m_ringInitialized) {
        ma_pcm_rb_uninit(&m_ring);
        m_ringInitialized = false;
    }
    m_pending.clear();
    m_pendingOffset = 0;
    m_segments.clear();
    m_totalBytes = 0;
    m_playedFrames.store(0, std::memory_order_relaxed);
    m_inputFinished = false;
    m_throttled = false;
    m_drainTimer.invalidate();
    if (m_started) {
        m_started = false;
        emit activeChanged(false);
    }
}

void StreamPlayer::audioCallback(ma_device* device, void* output, const void*, ma_uint32 frames) {
    auto* self = static_cast<StreamPlayer*>(device->pUserData);
    const auto bytesPerFrame = static_cast<std::size_t>(self->m_bytesPerFrame);
    auto* destination = static_cast<char*>(output);
    std::memset(destination, 0, static_cast<std::size_t>(frames) * bytesPerFrame);
    ma_uint32 remaining = frames;
    while (remaining) {
        ma_uint32 available = remaining;
        void* source = nullptr;
        if (ma_pcm_rb_acquire_read(&self->m_ring, &available, &source) != MA_SUCCESS || !available)
            break;
        const auto bytes = static_cast<std::size_t>(available) * bytesPerFrame;
        std::memcpy(destination, source, bytes);
        ma_pcm_rb_commit_read(&self->m_ring, available);
        self->m_playedFrames.fetch_add(available, std::memory_order_relaxed);
        destination += bytes;
        remaining -= available;
    }
}

} // namespace magneto
