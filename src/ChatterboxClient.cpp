#include "ChatterboxClient.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QScopedValueRollback>

namespace magneto {
namespace {
constexpr qsizetype maxEventBytes = 16 * 1024 * 1024;
constexpr qsizetype maxHealthBytes = 64 * 1024;
constexpr qint64 readBlockBytes = 64 * 1024;

bool validBaseUrl(const QUrl& url) {
    return url.isValid() && !url.host().isEmpty() &&
           (url.scheme() == "http" || url.scheme() == "https");
}
}

ChatterboxClient::ChatterboxClient(const QUrl& baseUrl, QObject* parent)
    : SpeechSynthesizer(parent), m_baseUrl(baseUrl), m_network(new QNetworkAccessManager(this)) {
    m_healthTimer.setInterval(5000);
    connect(&m_healthTimer, &QTimer::timeout, this, &ChatterboxClient::checkHealth);
}

void ChatterboxClient::startHealthMonitoring() {
    if (m_healthTimer.isActive())
        return;
    checkHealth();
    m_healthTimer.start();
}

void ChatterboxClient::checkHealth() {
    if (m_healthReply)
        return;
    if (!validBaseUrl(m_baseUrl)) {
        setServiceStatus(ServiceStatus::Unavailable, "Invalid Chatterbox service URL.");
        return;
    }

    QNetworkRequest request(m_baseUrl.resolved(QUrl("/health")));
    request.setTransferTimeout(3000);
    m_healthData.clear();
    m_healthTooLarge = false;
    m_healthReply = m_network->get(request);
    auto* reply = m_healthReply;
    reply->setReadBufferSize(maxHealthBytes + 1);
    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        m_healthData += reply->readAll();
        if (m_healthData.size() > maxHealthBytes) {
            m_healthTooLarge = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_healthReply = nullptr;
        if (m_healthTooLarge) {
            setServiceStatus(ServiceStatus::Unavailable, "Chatterbox health response is too large.");
        } else if (reply->error() != QNetworkReply::NoError) {
            setServiceStatus(ServiceStatus::Unavailable, "Chatterbox service: " + reply->errorString());
        } else {
            m_healthData += reply->readAll();
            const auto response = QJsonDocument::fromJson(m_healthData);
            const auto object = response.object();
            const auto status = object.value("status");
            const auto loaded = object.value("model_loaded");
            if (m_healthData.size() > maxHealthBytes || !response.isObject() ||
                !status.isString() || !loaded.isBool()) {
                setServiceStatus(ServiceStatus::Unavailable, "Invalid Chatterbox health response.");
            } else if (status.toString() == "healthy" && loaded.toBool()) {
                setServiceStatus(ServiceStatus::Ready, "Chatterbox model is ready.");
            } else if (status.toString() == "initializing" || status.toString() == "starting") {
                QString detail = object.value("initialization_progress").toString();
                if (detail.isEmpty())
                    detail = "Chatterbox model is loading.";
                setServiceStatus(ServiceStatus::Loading, detail);
            } else {
                QString detail = object.value("initialization_error").toString();
                if (detail.isEmpty() && status.toString() == "healthy")
                    detail = "Chatterbox model is not loaded.";
                else if (detail.isEmpty())
                    detail = "Chatterbox model is unavailable (" + status.toString() + ").";
                setServiceStatus(ServiceStatus::Unavailable, detail);
            }
        }
        reply->deleteLater();
    });
}

void ChatterboxClient::setServiceStatus(ServiceStatus status, const QString& detail) {
    if (m_serviceStatus == status && m_serviceDetail == detail)
        return;
    m_serviceStatus = status;
    m_serviceDetail = detail;
    emit serviceStatusChanged();
}

void ChatterboxClient::speak(const QString& text) {
    if (m_reply) {
        emit errorOccurred("A speech request is already in progress.");
        return;
    }
    if (!validBaseUrl(m_baseUrl)) {
        emit errorOccurred("Invalid Chatterbox service URL.");
        return;
    }
    if (text.trimmed().isEmpty()) {
        emit errorOccurred("Chatterbox text must not be empty.");
        return;
    }
    m_buffer.clear();
    m_eventData.clear();
    m_failed = m_formatSeen = m_audioSeen = m_done = false;
    m_paused = m_replyFinished = m_eofHandled = false;
    QNetworkRequest request(m_baseUrl.resolved(QUrl("/v1/audio/speech")));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "text/event-stream");
    const QJsonObject body{{"input", text}, {"stream_format", "sse"}};
    m_reply = m_network->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    auto* reply = m_reply;
    reply->setReadBufferSize(readBlockBytes);
    connect(reply, &QNetworkReply::readyRead, this, &ChatterboxClient::readAvailable);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (m_reply != reply)
            return;
        m_replyFinished = true;
        readAvailable();
    }, Qt::QueuedConnection);
}

void ChatterboxClient::cancel() {
    m_paused = false;
    if (!m_reply)
        return;
    auto* reply = m_reply;
    m_reply = nullptr;
    disconnect(reply, nullptr, this, nullptr);
    reply->abort();
    reply->deleteLater();
    m_buffer.clear();
    m_eventData.clear();
}

void ChatterboxClient::setPaused(bool paused) {
    if (m_paused == paused)
        return;
    m_paused = paused;
    if (!paused)
        readAvailable();
}

void ChatterboxClient::finishReply() {
    auto* reply = m_reply;
    const bool succeeded = !m_failed;
    m_reply = nullptr;
    reply->deleteLater();
    if (succeeded)
        emit completed();
}

void ChatterboxClient::readAvailable() {
    if (!m_reply || m_paused || m_reading)
        return;
    const QScopedValueRollback<bool> reading(m_reading, true);
    auto* reply = m_reply;
    if (m_failed) {
        if (m_replyFinished)
            finishReply();
        return;
    }
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray contentType = reply->rawHeader("Content-Type").toLower();
    if (reply->error() != QNetworkReply::NoError &&
        (status >= 400 || !contentType.startsWith("text/event-stream"))) {
        if (m_replyFinished) {
            fail(reply->errorString());
            if (m_reply == reply)
                finishReply();
        }
        return;
    }
    if (status >= 400) {
        reply->readAll();
        if (m_replyFinished) {
            fail("Chatterbox returned HTTP status " + QString::number(status) + ".");
            if (m_reply == reply)
                finishReply();
        }
        return;
    }
    if (!contentType.startsWith("text/event-stream")) {
        fail("Chatterbox returned an unexpected content type.");
        if (m_reply == reply && m_replyFinished)
            finishReply();
        return;
    }
    while (m_reply == reply && !m_failed && !m_paused) {
        const qsizetype newline = m_buffer.indexOf('\n');
        if (newline >= 0) {
            if (newline + m_eventData.size() > maxEventBytes) {
                fail("Chatterbox audio event exceeds the size limit.");
                break;
            }
            QByteArray line = m_buffer.left(newline);
            m_buffer.remove(0, newline + 1);
            if (line.endsWith('\r'))
                line.chop(1);
            if (line.isEmpty()) {
                if (!m_eventData.isEmpty()) {
                    const QByteArray event = std::move(m_eventData);
                    m_eventData.clear();
                    processEvent(event);
                }
            } else if (line.startsWith("data:")) {
                line.remove(0, 5);
                if (line.startsWith(' '))
                    line.remove(0, 1);
                if (!m_eventData.isEmpty())
                    m_eventData += '\n';
                m_eventData += line;
            }
        } else if (m_buffer.size() + m_eventData.size() > maxEventBytes) {
            fail("Chatterbox audio event exceeds the size limit.");
        } else if (reply->bytesAvailable() > 0) {
            const QByteArray data = reply->read(readBlockBytes);
            if (data.isEmpty()) {
                fail("Failed to read the Chatterbox audio stream.");
                break;
            }
            m_buffer += data;
        } else if (m_replyFinished && !m_eofHandled &&
                   (!m_buffer.isEmpty() || !m_eventData.isEmpty())) {
            m_eofHandled = true;
            m_buffer += "\n\n";
        } else {
            break;
        }
    }
    if (m_reply != reply || m_paused)
        return;
    if (m_replyFinished) {
        if (!m_failed && reply->error() != QNetworkReply::NoError)
            fail(reply->errorString());
        else if (!m_failed && !m_done)
            fail("Chatterbox stream ended before its completion event.");
        if (m_reply == reply)
            finishReply();
    }
}

void ChatterboxClient::processEvent(const QByteArray& data) {
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        fail("Invalid Chatterbox streaming event: " + parseError.errorString());
        return;
    }
    const auto object = document.object();
    const QString type = object.value("type").toString();
    if (m_done) {
        fail("Chatterbox sent audio after its completion event.");
    } else if (type == "speech.audio.info") {
        const auto rate = object.value("sample_rate");
        const auto channels = object.value("channels");
        const auto bits = object.value("bits_per_sample");
        if (m_formatSeen || !rate.isDouble() || !channels.isDouble() || !bits.isDouble() ||
            rate.toInt() < 8000 || rate.toInt() > 192000 ||
            channels.toInt() < 1 || channels.toInt() > 2 || bits.toInt() != 16) {
            fail("Unsupported Chatterbox audio format.");
            return;
        }
        m_formatSeen = true;
        emit audioFormat(rate.toInt(), channels.toInt());
    } else if (type == "speech.audio.delta") {
        const auto audio = object.value("audio");
        if (!m_formatSeen || !audio.isString()) {
            fail("Invalid Chatterbox audio event.");
            return;
        }
        const auto decoded = QByteArray::fromBase64Encoding(audio.toString().toLatin1(),
                                                            QByteArray::AbortOnBase64DecodingErrors);
        if (!decoded || decoded.decoded.isEmpty()) {
            fail("Invalid Chatterbox audio data.");
            return;
        }
        m_audioSeen = true;
        emit audioReceived(decoded.decoded);
    } else if (type == "speech.audio.done") {
        if (!m_formatSeen || !m_audioSeen) {
            fail("Chatterbox completed without audio.");
            return;
        }
        m_done = true;
    } else if (type == "error") {
        fail("Chatterbox: " + object.value("message").toString("Unknown streaming error."));
    } else {
        fail("Unknown Chatterbox streaming event.");
    }
}

void ChatterboxClient::fail(const QString& error) {
    if (m_failed)
        return;
    m_failed = true;
    const QPointer<QNetworkReply> reply(m_reply);
    emit errorOccurred(error);
    if (reply && m_reply == reply && reply->isRunning())
        reply->abort();
}

} // namespace magneto
