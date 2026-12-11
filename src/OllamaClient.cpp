#include "OllamaClient.h"
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <iostream>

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
    };
    auto state = std::make_shared<RequestState>();
    state->onComplete = onComplete;
    state->onStream = onStream;
    state->onError = onError;
    state->stream = stream;

    QObject::connect(reply, &QNetworkReply::readyRead, [reply, state]() {
        QByteArray data = reply->readAll();
        if (data.isEmpty()) return;

        if (!state->stream) {
            state->buffer.append(data.toStdString());
        } else if (state->onStream) {
            state->buffer.append(data.toStdString());
            
            size_t pos;
            while ((pos = state->buffer.find('\n')) != std::string::npos) {
                std::string line = state->buffer.substr(0, pos);
                state->buffer.erase(0, pos + 1);
                
                if (line.empty()) continue;

                try {
                    auto j = JSON::parse(line);
                    state->onStream(j);
                } catch (const JSON::parse_error& e) {
                    // If it's not a full JSON yet, we might need more data.
                    // Since we're splitting by newline, it should be a full object.
                    // If it fails, it might be a partial line that didn't end in \n
                    // but for Ollama, \n is the delimiter.
                }
            }
        }
    });

    QObject::connect(reply, &QNetworkReply::finished, [reply, state]() {
        if (reply->error() != QNetworkReply::NoError) {
            if (state->onError) {
                state->onError(reply->errorString().toStdString());
            }
        } else {
            if (state->stream) {
                // In streaming mode, the last chunk might not have a \n
                if (!state->buffer.empty() && state->onStream) {
                    try {
                        auto j = JSON::parse(state->buffer);
                        state->onStream(j);
                    } catch (...) {}
                }
                if (state->onComplete) {
                    state->onComplete({}); // Empty JSON for completion in stream mode or signal end
                }
            } else {
                // Non-streaming mode
                try {
                    state->buffer.append(reply->readAll().toStdString());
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
