#include "LocalTtsClient.h"
#include <audiocpp.h>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <memory>

namespace magneto {
namespace {

class TtsWorker : public QObject {
public:
    ~TtsWorker() override {
        audiocpp_session_free(session);
        audiocpp_model_free(model);
        audiocpp_registry_free(registry);
    }

    QString load(const QString& path) {
        if ((audiocpp_abi_version() >> 16) != AUDIOCPP_ABI_VERSION_MAJOR)
            return loadError = "Incompatible audio.cpp library ABI.";
        if (!QFileInfo(path).isFile())
            return loadError = "Local speech model not found: " + path;
        const audiocpp_model_config config{"kokoro_tts", nullptr, nullptr, nullptr};
        const audiocpp_backend_config backend{"cpu", 0, 4};
        const QByteArray encodedPath = QFile::encodeName(path);
        if (audiocpp_registry_create(nullptr, &registry) != AUDIOCPP_OK ||
            audiocpp_model_load(registry, encodedPath.constData(), &config, nullptr, &model) != AUDIOCPP_OK ||
            audiocpp_session_create(model, "tts", "offline", &backend, nullptr, &session) != AUDIOCPP_OK)
            return loadError = QString("Cannot load local speech model: %1").arg(QString::fromUtf8(audiocpp_last_error()));
        return {};
    }

    QString synthesize(const QString& text, QByteArray& audio, int& rate, int& channels) {
        if (!session)
            return loadError.isEmpty() ? "Local speech model is not available." : loadError;
        using Request = std::unique_ptr<audiocpp_request, decltype(&audiocpp_request_free)>;
        using Result = std::unique_ptr<audiocpp_result, decltype(&audiocpp_result_free)>;
        Request request(audiocpp_request_create(), audiocpp_request_free);
        if (!request)
            return "Cannot create local speech request.";
        const QByteArray utf8 = text.toUtf8();
        audiocpp_result* rawResult = nullptr;
        if (audiocpp_request_set_text(request.get(), utf8.constData(), "en-us") != AUDIOCPP_OK ||
            audiocpp_request_set_voice_id(request.get(), "af_heart") != AUDIOCPP_OK ||
            audiocpp_session_run(session, request.get(), &rawResult) != AUDIOCPP_OK)
            return QString("Local speech synthesis failed: %1").arg(QString::fromUtf8(audiocpp_last_error()));
        Result result(rawResult, audiocpp_result_free);
        const float* samples = nullptr;
        size_t frames = 0;
        if (audiocpp_result_audio(result.get(), &samples, &frames, &rate, &channels) != AUDIOCPP_OK)
            return QString("Local speech produced no audio: %1").arg(QString::fromUtf8(audiocpp_last_error()));
        constexpr size_t maxBytes = 32 * 1024 * 1024;
        if (!samples || !frames || rate < 8000 || rate > 192000 || channels < 1 || channels > 2 ||
            frames > maxBytes / (static_cast<size_t>(channels) * 2))
            return "Local speech produced an invalid or oversized audio buffer.";
        const size_t count = frames * static_cast<size_t>(channels);
        audio.resize(static_cast<qsizetype>(count * 2));
        for (size_t i = 0; i < count; ++i) {
            if (!std::isfinite(samples[i]))
                return "Local speech produced invalid audio samples.";
            const auto sample = static_cast<qint16>(std::clamp(samples[i], -1.0f, 1.0f) * 32767.0f);
            qToLittleEndian(sample, reinterpret_cast<uchar*>(audio.data()) + i * 2);
        }
        return {};
    }

private:
    audiocpp_registry* registry = nullptr;
    audiocpp_model* model = nullptr;
    audiocpp_session* session = nullptr;
    QString loadError;
};

} // namespace

LocalTtsClient::LocalTtsClient(const QString& modelPath, QObject* parent)
    : SpeechSynthesizer(parent), m_worker(new TtsWorker), m_modelPath(modelPath) {
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread.start();
}

LocalTtsClient::~LocalTtsClient() {
    m_thread.quit();
    m_thread.wait();
}

void LocalTtsClient::setStatus(ServiceStatus status, const QString& detail) {
    if (m_status == status && m_detail == detail)
        return;
    m_status = status;
    m_detail = detail;
    emit serviceStatusChanged();
}

void LocalTtsClient::startHealthMonitoring() {
    if (m_loadStarted)
        return;
    m_loadStarted = true;
    setStatus(ServiceStatus::Loading, "Loading local speech model.");
    auto* worker = static_cast<TtsWorker*>(m_worker);
    QMetaObject::invokeMethod(worker, [this, worker, path = m_modelPath]() {
        const QString error = worker->load(path);
        QMetaObject::invokeMethod(this, [this, error]() {
            setStatus(error.isEmpty() ? ServiceStatus::Ready : ServiceStatus::Unavailable,
                      error.isEmpty() ? "Local speech model is ready." : error);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void LocalTtsClient::speak(const QString& text) {
    if (m_busy) {
        emit errorOccurred("A local speech request is already active.");
        return;
    }
    if (text.trimmed().isEmpty()) {
        emit errorOccurred("Cannot synthesize empty speech text.");
        return;
    }
    startHealthMonitoring();
    m_busy = true;
    const quint64 generation = ++m_generation;
    auto* worker = static_cast<TtsWorker*>(m_worker);
    QMetaObject::invokeMethod(worker, [this, worker, text, generation]() {
        if (generation != m_generation.load())
            return;
        QByteArray audio;
        int rate = 0;
        int channels = 0;
        const QString error = worker->synthesize(text, audio, rate, channels);
        QMetaObject::invokeMethod(this, [this, generation, error, audio = std::move(audio), rate, channels]() {
            if (generation != m_generation.load())
                return;
            if (!error.isEmpty()) {
                m_busy = false;
                emit errorOccurred(error);
                return;
            }
            m_audio = audio;
            m_offset = 0;
            emit audioFormat(rate, channels);
            if (generation == m_generation.load())
                deliver();
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void LocalTtsClient::cancel() {
    ++m_generation;
    m_busy = false;
    m_paused = false;
    m_audio.clear();
    m_offset = 0;
}

void LocalTtsClient::setPaused(bool paused) {
    m_paused = paused;
    if (!paused)
        deliver();
}

void LocalTtsClient::deliver() {
    if (!m_busy || m_audio.isEmpty())
        return;
    const quint64 generation = m_generation.load();
    while (!m_paused && m_offset < m_audio.size()) {
        const QByteArray chunk = m_audio.mid(m_offset, 64 * 1024);
        m_offset += chunk.size();
        emit audioReceived(chunk);
        if (generation != m_generation.load())
            return;
    }
    if (m_offset == m_audio.size()) {
        m_audio.clear();
        m_offset = 0;
        m_busy = false;
        emit completed();
    }
}

} // namespace magneto
