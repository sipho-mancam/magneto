#include "SpeechOutput.h"
#include "AudioDeviceManager.h"
#include "Playback.h"
#include "RecordingManager.h"
#include <QDir>
#include <algorithm>
#include <functional>
#include <spdlog/spdlog.h>
#include <utility>

namespace magneto {

SpeechOutput::SpeechOutput(const QUrl& baseUrl, AudioDeviceManager* devices, Playback* playback,
                           RecordingManager* recording, QObject* parent)
    : QObject(parent), m_client(baseUrl, this), m_player(this),
      m_chunkWriter(QDir::current().filePath("audio_chunks")),
      m_devices(devices), m_playback(playback), m_recording(recording) {
    connect(&m_client, &ChatterboxClient::serviceStatusChanged,
            this, &SpeechOutput::serviceStatusChanged);
    connect(&m_client, &ChatterboxClient::audioFormat, this, [this](int rate, int channels) {
        m_chunkWriter.beginStream(rate, channels);
        if (m_playerSession) {
            if (rate != m_sampleRate || channels != m_channels)
                failRequest("Chatterbox changed audio format during speech playback.");
            return;
        }
        if (m_playback->isPlaying() || m_recording->isRecording()) {
            fail("Stop manual recording or playback before speech playback.");
            return;
        }
        for (const auto& device : m_devices->listDevices()) {
            if (device.type == DeviceType::Playback && device.name == m_sessionDeviceName) {
                if (m_player.initialize(rate, channels, m_devices->getContext(), device.id)) {
                    m_sampleRate = rate;
                    m_channels = channels;
                    m_playerSession = true;
                }
                return;
            }
        }
        fail("Playback device not found: " + m_sessionDeviceName);
    });
    connect(&m_client, &ChatterboxClient::audioReceived, this,
            [this](const QByteArray& pcm) {
        spdlog::info("Received Chatterbox audio chunk: {} bytes, {} Hz, {} channel(s).",
                     pcm.size(), m_sampleRate, m_channels);
        m_chunkWriter.append(pcm);
        if (!m_segmentBegun) {
            if (!m_player.beginSegment(m_requestText))
                return;
            m_segmentBegun = true;
        }
        if (m_player.append(pcm) && (m_player.throttled() || m_chunkWriter.throttled()))
            m_client.setPaused(true);
    });
    connect(&m_client, &ChatterboxClient::completed, this,
            [this]() {
        m_chunkWriter.finishStream();
        if (m_player.discardIncompleteFrame()) {
            failRequest("Chatterbox returned an incomplete audio frame.");
            return;
        }
        if (!m_player.endSegment())
            return;
        m_requestActive = false;
        pump();
    });
    connect(&m_client, &ChatterboxClient::errorOccurred, this, &SpeechOutput::failRequest);
    connect(&m_player, &StreamPlayer::errorOccurred, this, &SpeechOutput::fail);
    connect(&m_chunkWriter, &AudioChunkWriter::errorOccurred,
            this, &SpeechOutput::setOutputError, Qt::QueuedConnection);
    const auto resumeReads = [this]() {
        if (!m_player.throttled() && !m_chunkWriter.throttled())
            m_client.setPaused(false);
    };
    connect(&m_player, &StreamPlayer::bufferAvailable, this, resumeReads, Qt::QueuedConnection);
    connect(&m_chunkWriter, &AudioChunkWriter::bufferAvailable, this, resumeReads, Qt::QueuedConnection);
    connect(&m_player, &StreamPlayer::activeChanged, this, [this](bool active) {
        if (active && !m_outputError.isEmpty()) {
            m_outputError.clear();
            emit outputErrorChanged();
        }
        emit playbackActiveChanged(active);
    });
    connect(&m_player, &StreamPlayer::segmentStarted, this, [this](const QString& text) {
        --m_segmentsAhead;
        setCurrentText(text);
        emit speechSegmentStarted();
        pump();
    });
    connect(&m_player, &StreamPlayer::drained, this, [this]() {
        const bool wasActive = active();
        m_playerSession = false;
        m_inputFinishing = false;
        pump();
        if (wasActive && !active()) {
            setCurrentText({});
            emit activeChanged();
        }
    });
}

QString SpeechOutput::serviceStatus() const {
    switch (m_client.serviceStatus()) {
    case ChatterboxClient::ServiceStatus::Checking: return "checking";
    case ChatterboxClient::ServiceStatus::Ready: return "ready";
    case ChatterboxClient::ServiceStatus::Loading: return "loading";
    case ChatterboxClient::ServiceStatus::Unavailable: return "unavailable";
    }
    Q_UNREACHABLE();
}

void SpeechOutput::setDeviceName(const QString& name) {
    if (m_deviceName == name)
        return;
    m_deviceName = name;
    emit deviceNameChanged();
}

void SpeechOutput::beginResponse(int command) {
    if (m_responses.size() >= 32) {
        fail("Too many speech responses are queued.");
        return;
    }
    const bool wasActive = active();
    if (!wasActive)
        m_sessionDeviceName = m_deviceName;
    if (m_inputFinishing) {
        m_player.resumeInput();
        m_inputFinishing = false;
    }
    m_responses.emplace_back();
    m_responses.back().command = command;
    if (!wasActive)
        emit activeChanged();
}

SpeechOutput::Response* SpeechOutput::findResponse(int command) {
    auto it = std::find_if(m_responses.begin(), m_responses.end(),
                           [command](const Response& response) { return response.command == command; });
    return it == m_responses.end() ? nullptr : &*it;
}

void SpeechOutput::appendResponse(int command, const QString& text) {
    auto* response = findResponse(command);
    if (!response)
        return;
    std::function<void(QChar)> appendPlain;
    appendPlain = [response, &appendPlain](QChar ch) {
        if (!response->annotationClosers.isEmpty()) {
            const bool bracket = response->annotationClosers.front() == ']';
            if (ch == '(' || ch == '[') {
                response->annotationClosers += ch == '(' ? QChar(')') : QChar(']');
                if (bracket)
                    response->bracketLabel += ch;
            } else if (ch == response->annotationClosers.back()) {
                response->annotationClosers.chop(1);
                if (bracket && response->annotationClosers.isEmpty())
                    response->awaitingLinkTarget = true;
                else if (bracket)
                    response->bracketLabel += ch;
            } else if (bracket) {
                response->bracketLabel += ch;
            }
            return;
        }
        if (response->awaitingLinkTarget) {
            response->awaitingLinkTarget = false;
            const QString label = std::move(response->bracketLabel);
            response->bracketLabel.clear();
            if (ch == '(') {
                if (!response->imageLabel) {
                    for (QChar part : label)
                        appendPlain(part);
                }
                response->separateAfterAnnotation =
                    !response->pending.isEmpty() && response->pending.back().isLetterOrNumber();
                response->annotationClosers += ')';
                response->imageLabel = false;
                return;
            }
            response->imageLabel = false;
        }
        if (ch == '(' || ch == '[') {
            response->imageLabel = ch == '[' && response->pending.endsWith('!');
            if (response->imageLabel)
                response->pending.chop(1);
            response->separateAfterAnnotation = response->separateAfterAnnotation ||
                (!response->pending.isEmpty() && response->pending.back().isLetterOrNumber());
            response->annotationClosers += ch == '(' ? QChar(')') : QChar(']');
            return;
        }
        if (ch == '*' || ch == '`' || ch == '\\' ||
            (ch == '#' && (response->pending.isEmpty() || response->pending.endsWith(' '))))
            return;
        if (ch == '|' || ch == '_' || ch == '~')
            ch = ' ';
        if (ch.isSpace()) {
            if (!response->pending.isEmpty() && !response->pending.back().isSpace())
                response->pending += ' ';
        } else {
            if (response->separateAfterAnnotation && ch.isLetterOrNumber())
                response->pending += ' ';
            if (QStringLiteral(",.;:!?").contains(ch) && response->pending.endsWith(' '))
                response->pending.chop(1);
            response->pending += ch;
        }
        response->separateAfterAnnotation = false;
    };

    auto appendMarkdown = [response, &appendPlain](QChar ch) {
        if (ch == '\n' || ch == '\r') {
            if (!response->linePrefix.startsWith('|') &&
                (response->linePrefix.size() < 3 || response->linePrefix.front() != '-')) {
                for (QChar prefix : response->linePrefix)
                    appendPlain(prefix);
            }
            response->linePrefix.clear();
            response->lineStart = true;
            response->fenceLine = false;
            response->openingBackticks = 0;
            appendPlain(' ');
            return;
        }
        if (response->fenceLine)
            return;
        if (response->lineStart) {
            if (!response->linePrefix.isEmpty()) {
                const QChar first = response->linePrefix.front();
                if (first == '|' && (ch == '|' || ch == '-' || ch == ':' || ch.isSpace())) {
                    response->linePrefix += ch;
                    return;
                }
                if (first == '-' && ch == '-') {
                    response->linePrefix += ch;
                    return;
                }
                if (first.isDigit() && ch.isDigit() && response->linePrefix.back().isDigit()) {
                    response->linePrefix += ch;
                    return;
                }
                if (first.isDigit() && (ch == '.' || ch == ')') && response->linePrefix.back().isDigit()) {
                    response->linePrefix += ch;
                    return;
                }
                if (ch.isSpace() && (!first.isDigit() || !response->linePrefix.back().isDigit())) {
                    response->linePrefix.clear();
                    response->lineStart = false;
                    appendPlain(' ');
                    return;
                }
                for (QChar prefix : response->linePrefix)
                    appendPlain(prefix);
                response->linePrefix.clear();
                response->lineStart = false;
            } else if (ch.isSpace()) {
                appendPlain(' ');
                return;
            } else if (ch == '`' || ch == '~') {
                if (++response->openingBackticks == 3)
                    response->fenceLine = true;
                return;
            } else if (ch == '#' || ch == '>' || ch == '*') {
                return;
            } else if (ch.isDigit() || ch == '-' || ch == '+' || ch == '|') {
                response->linePrefix += ch;
                return;
            } else {
                response->lineStart = false;
            }
        }
        appendPlain(ch);
    };

    auto appendHtml = [response, &appendMarkdown](QChar ch) {
        if (!response->htmlTag.isEmpty()) {
            if (response->htmlTag.size() == 1 && !ch.isLetter() && ch != '/' && ch != '!' && ch != '?') {
                appendMarkdown('<');
                response->htmlTag.clear();
                appendMarkdown(ch);
            } else if (ch == '>') {
                if (response->htmlTag.startsWith("<br", Qt::CaseInsensitive) ||
                    response->htmlTag.startsWith("</p", Qt::CaseInsensitive))
                    appendMarkdown(' ');
                response->htmlTag.clear();
            } else {
                response->htmlTag += ch;
                if (response->htmlTag.size() > 4096) {
                    for (QChar part : response->htmlTag)
                        appendMarkdown(part);
                    response->htmlTag.clear();
                }
            }
        } else if (ch == '<') {
            response->htmlTag = '<';
        } else {
            appendMarkdown(ch);
        }
    };

    auto appendCodePoint = [response, &appendHtml](char32_t codePoint) {
        if (codePoint == 0x20e3) {
            if (!response->linePrefix.isEmpty() && response->linePrefix.back().isDigit())
                response->linePrefix.chop(1);
            else if (!response->pending.isEmpty() &&
                     (response->pending.back().isDigit() || response->pending.back() == '#'))
                response->pending.chop(1);
            return;
        }
        if (codePoint == 0x200d || (codePoint >= 0xfe00 && codePoint <= 0xfe0f) ||
            (codePoint >= 0x1f3fb && codePoint <= 0x1f3ff) ||
            (codePoint >= 0xe0020 && codePoint <= 0xe007f) ||
            (codePoint >= 0xe0100 && codePoint <= 0xe01ef))
            return;
        if (QChar::category(codePoint) == QChar::Symbol_Other) {
            appendHtml(' ');
            return;
        }
        if (codePoint <= 0xffff) {
            appendHtml(QChar(static_cast<char16_t>(codePoint)));
        } else {
            appendHtml(QChar::highSurrogate(codePoint));
            appendHtml(QChar::lowSurrogate(codePoint));
        }
    };
    for (QChar ch : text) {
        if (!response->highSurrogate.isNull()) {
            if (ch.isLowSurrogate()) {
                appendCodePoint(QChar::surrogateToUcs4(response->highSurrogate, ch));
                response->highSurrogate = {};
                continue;
            }
            appendHtml(response->highSurrogate);
            response->highSurrogate = {};
        }
        if (ch.isHighSurrogate())
            response->highSurrogate = ch;
        else
            appendCodePoint(ch.unicode());
    }
    qsizetype queued = 0;
    for (const auto& item : m_responses) {
        queued += item.pending.size() + item.annotationClosers.size() + item.linePrefix.size() +
                  item.htmlTag.size() + item.bracketLabel.size();
        for (const auto& segment : item.segments)
            queued += segment.size();
    }
    if (queued > 30000) {
        fail("Speech text queue exceeded its size limit.");
        return;
    }
    queueSpeech(*response);
    pump();
}

void SpeechOutput::finishResponse(int command) {
    auto* response = findResponse(command);
    if (!response)
        return;
    if (!response->linePrefix.isEmpty() && response->annotationClosers.isEmpty() &&
        !response->linePrefix.startsWith('|') &&
        (response->linePrefix.size() < 3 || response->linePrefix.front() != '-')) {
        response->pending += response->linePrefix;
    }
    response->linePrefix.clear();
    if (!response->htmlTag.isEmpty() && response->annotationClosers.isEmpty())
        response->pending += response->htmlTag;
    response->htmlTag.clear();
    if (!response->highSurrogate.isNull()) {
        spdlog::warn("Speech output: discarding an incomplete Unicode character.");
        response->highSurrogate = {};
    }
    response->finished = true;
    queueSpeech(*response);
    pump();
}

void SpeechOutput::failResponse(int command) {
    auto* response = findResponse(command);
    if (!response)
        return;
    response->pending.clear();
    response->segments.clear();
    response->finished = true;
    pump();
}

void SpeechOutput::queueSpeech(Response& response) {
    constexpr qsizetype wordsPerChunk = 300;
    constexpr qsizetype minimumSentenceWords = 30;
    while (!response.pending.isEmpty()) {
        qsizetype words = 0;
        qsizetype cursor = 0;
        qsizetype cut = 0;
        qsizetype sentenceCut = 0;
        while (cursor < response.pending.size() && words < wordsPerChunk) {
            while (cursor < response.pending.size() && response.pending[cursor].isSpace())
                ++cursor;
            const qsizetype start = cursor;
            while (cursor < response.pending.size() && !response.pending[cursor].isSpace())
                ++cursor;
            if (start == cursor || (cursor == response.pending.size() && !response.finished))
                break;
            ++words;
            cut = cursor;
            if (words >= minimumSentenceWords &&
                QStringLiteral(".!?").contains(response.pending[cursor - 1]))
                sentenceCut = cursor;
        }
        if (!response.finished && words < wordsPerChunk)
            cut = sentenceCut;
        if (!cut)
            break;
        response.segments.enqueue(response.pending.left(cut).simplified());
        response.pending.remove(0, cut);
        while (!response.pending.isEmpty() && response.pending.front().isSpace())
            response.pending.remove(0, 1);
    }
}

void SpeechOutput::setCurrentText(const QString& text) {
    if (m_currentText == text)
        return;
    m_currentText = text;
    emit currentTextChanged();
}

void SpeechOutput::pump() {
    if (m_requestActive)
        return;
    const bool wasActive = active();
    while (!m_responses.empty()) {
        auto& response = m_responses.front();
        if (!response.segments.isEmpty()) {
            if (m_segmentsAhead > 0)
                return;
            m_requestText = response.segments.dequeue();
            m_requestActive = true;
            m_segmentBegun = false;
            ++m_segmentsAhead;
            m_client.speak(m_requestText);
            return;
        }
        if (!response.finished)
            return;
        m_responses.pop_front();
    }
    if (m_playerSession && !m_inputFinishing) {
        m_inputFinishing = true;
        m_player.finishInput();
    }
    if (wasActive && !active()) {
        setCurrentText({});
        emit activeChanged();
    }
}

void SpeechOutput::reset() {
    const bool wasActive = active();
    m_client.cancel();
    m_chunkWriter.finishStream();
    m_player.stop();
    m_requestActive = false;
    m_playerSession = false;
    m_inputFinishing = false;
    m_segmentBegun = false;
    m_sampleRate = 0;
    m_channels = 0;
    m_segmentsAhead = 0;
    m_requestText.clear();
    m_responses.clear();
    setCurrentText({});
    if (wasActive)
        emit activeChanged();
}

void SpeechOutput::failRequest(const QString& error) {
    if (!m_playerSession) {
        fail(error);
        return;
    }
    const bool wasActive = active();
    m_client.cancel();
    m_chunkWriter.finishStream();
    m_requestActive = false;
    m_responses.clear();
    const int discarded = m_player.discardIncompleteFrame();
    reportError(discarded ? error + " An incomplete audio frame was discarded." : error);
    if (m_player.active()) {
        m_inputFinishing = true;
        m_player.finishInput();
    } else {
        m_player.stop();
        m_playerSession = false;
        m_inputFinishing = false;
        setCurrentText({});
        if (wasActive)
            emit activeChanged();
    }
}

void SpeechOutput::setOutputError(const QString& error) {
    if (m_outputError != error) {
        m_outputError = error;
        emit outputErrorChanged();
    }
    emit errorOccurred(error);
}

void SpeechOutput::reportError(const QString& error) {
    spdlog::error("Speech output: {}", error.toStdString());
    setOutputError(error);
}

void SpeechOutput::fail(const QString& error) {
    reset();
    reportError(error);
}

} // namespace magneto
