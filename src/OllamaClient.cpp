#include "OllamaClient.h"
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>

namespace magneto {

OllamaClient::OllamaClient(const std::string& baseUrl, QObject* parent)
    : QObject(parent), m_baseUrl(baseUrl) {
    m_networkManager = new QNetworkAccessManager(this);
}

OllamaClient::~OllamaClient() {
}

void OllamaClient::chat(const std::string& model, 
                        const JSON& messages, 
                        bool stream, 
                        Callback onComplete, 
                        StreamCallback onStream,
                        ErrorCallback onError) {
    JSON body = {
        {"model", model},
        {"messages", messages},
        {"stream", stream}
    };
    sendRequest("/api/chat", body, stream, onComplete, onStream, onError);
}

void OllamaClient::generate(const std::string& model, 
                            const std::string& prompt, 
                            bool stream, 
                            Callback onComplete, 
                            StreamCallback onStream,
                            ErrorCallback onError) {
    JSON body = {
        {"model", model},
        {"prompt", prompt},
        {"stream", stream}
    };
    sendRequest("/api/generate", body, stream, onComplete, onStream, onError);
}

void OllamaClient::listModels(Callback onComplete, ErrorCallback onError) {
    sendRequest("/api/tags", {}, false, onComplete, nullptr, onError);
}

void OllamaClient::getEmbeddings(const std::string& model, 
                                 const std::string& prompt, 
                                 Callback onComplete, 
                                 ErrorCallback onError) {
    JSON body = {
        {"model", model},
        {"prompt", prompt}
    };
    sendRequest("/api/embeddings", body, false, onComplete, nullptr, onError);
}

void OllamaClient::pullModel(const std::string& model, 
                             Callback onComplete, 
                             StreamCallback onStream,
                             ErrorCallback onError) {
    JSON body = {
        {"name", model},
        {"stream", true}
    };
    sendRequest("/api/pull", body, true, onComplete, onStream, onError);
}

void OllamaClient::deleteModel(const std::string& model, 
                               Callback onComplete, 
                               ErrorCallback onError) {
    JSON body = {
        {"name", model}
    };
    sendRequest("/api/delete", body, false, onComplete, nullptr, onError);
}

void OllamaClient::showModel(const std::string& model, 
                             Callback onComplete, 
                             ErrorCallback onError) {
    JSON body = {
        {"name", model}
    };
    sendRequest("/api/show", body, false, onComplete, nullptr, onError);
}

void OllamaClient::sendRequest(const std::string& endpoint, 
                               const JSON& body, 
                               bool stream,
                               Callback onComplete, 
                               StreamCallback onStream,
                               ErrorCallback onError) {
    QUrl url(QString::fromStdString(m_baseUrl + endpoint));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QByteArray requestData = QByteArray::fromStdString(body.dump());
    QNetworkReply* reply = m_networkManager->post(request, requestData);

    struct RequestState {
        std::string buffer;
        Callback onComplete;
        StreamCallback onStream;
        ErrorCallback onError;
        bool stream;
        bool failed = false;
    };
    auto state = std::make_shared<RequestState>();
    state->onComplete = onComplete;
    state->onStream = onStream;
    state->onError = onError;
    state->stream = stream;

    const auto parseLine = [state](const std::string& line) {
        if (line.empty() || line == "\r")
            return;
        try {
            const auto json = JSON::parse(line);
            if (state->onStream)
                state->onStream(json);
        } catch (const JSON::parse_error& error) {
            state->failed = true;
            if (state->onError)
                state->onError("Invalid streamed JSON: " + std::string(error.what()));
        }
    };
    const auto readAvailable = [reply, state, parseLine]() {
        state->buffer.append(reply->readAll().toStdString());
        if (!state->stream || state->failed)
            return;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 400)
            return;
        std::size_t pos;
        while (!state->failed && (pos = state->buffer.find('\n')) != std::string::npos) {
            const std::string line = state->buffer.substr(0, pos);
            state->buffer.erase(0, pos + 1);
            if (line.size() > 1024 * 1024) {
                state->failed = true;
                if (state->onError)
                    state->onError("Ollama stream line exceeds the size limit.");
                break;
            }
            parseLine(line);
        }
        if (!state->failed && state->buffer.size() > 1024 * 1024) {
            state->failed = true;
            if (state->onError)
                state->onError("Ollama stream line exceeds the size limit.");
        }
        if (state->failed)
            reply->abort();
    };
    QObject::connect(reply, &QNetworkReply::readyRead, this, readAvailable);

    QObject::connect(reply, &QNetworkReply::finished, this, [reply, state, parseLine, readAvailable]() {
        if (state->failed) {
            reply->deleteLater();
            return;
        }
        readAvailable();
        if (state->failed) {
            reply->deleteLater();
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            if (state->onError) {
                state->onError(reply->errorString().toStdString());
            }
        } else {
            if (state->stream) {
                if (!state->buffer.empty())
                    parseLine(state->buffer);
                if (!state->failed && state->onComplete)
                    state->onComplete({});
            } else {
                try {
                    auto j = JSON::parse(state->buffer);
                    if (state->onComplete) {
                        state->onComplete(j);
                    }
                } catch (const JSON::parse_error& e) {
                    if (state->onError) {
                        state->onError("JSON Parse Error: " + std::string(e.what()));
                    }
                }
            }
        }
        reply->deleteLater();
    });
}

} // namespace magneto
