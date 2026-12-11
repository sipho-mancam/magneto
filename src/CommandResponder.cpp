#include "CommandResponder.h"
#include "CommandListModel.h"
#include "OllamaClient.h"
#include <QPointer>
#include <spdlog/spdlog.h>

namespace magneto {

CommandResponder::CommandResponder(CommandListModel* commands, OllamaClient* client,
                                   const QString& model, QObject* parent)
    : QObject(parent), m_commands(commands), m_client(client), m_model(model) {
    connect(m_commands, &CommandListModel::commandReady, this, &CommandResponder::submit);
    connect(m_commands, &QAbstractItemModel::modelReset, this, [this]() {
        ++m_generation;
        const bool wasStreaming = streaming();
        m_active.clear();
        if (wasStreaming)
            emit streamingChanged();
        emit responsesReset();
    });
}

void CommandResponder::finish(int command) {
    if (m_active.remove(command) && m_active.isEmpty())
        emit streamingChanged();
}

void CommandResponder::submit(int command, const QString& text) {
    m_commands->setResponsePending(command);
    const bool wasStreaming = streaming();
    m_active.insert(command);
    if (!wasStreaming)
        emit streamingChanged();
    emit responseStarted(command);
    const auto generation = m_generation;
    const QPointer<CommandResponder> self(this);
    const auto fail = [self, generation, command](const QString& error) {
        if (!self || generation != self->m_generation || !self->m_active.contains(command))
            return;
        spdlog::error("Ollama: {}", error.toStdString());
        self->m_commands->setResponseError(command, error);
        self->finish(command);
        emit self->responseFailed(command);
    };

    struct ResponseState {
        QString text;
        bool done = false;
    };
    const auto state = std::make_shared<ResponseState>();
    OllamaClient::JSON messages = OllamaClient::JSON::array({
        {{"role", "user"}, {"content", text.toUtf8().toStdString()}}
    });
    m_client->chat(m_model.toStdString(), messages, true,
        [self, generation, command, fail, state](const OllamaClient::JSON&) {
            if (!self || generation != self->m_generation || !self->m_active.contains(command))
                return;
            if (!state->done) {
                fail("Ollama response ended before completion.");
                return;
            }
            if (state->text.trimmed().isEmpty()) {
                fail("Ollama returned an empty response.");
                return;
            }
            self->m_commands->setResponse(command, state->text);
            self->finish(command);
            emit self->responseFinished(command);
        },
        [self, generation, command, fail, state](const OllamaClient::JSON& chunk) {
            if (!self || generation != self->m_generation || !self->m_active.contains(command))
                return;
            if (!chunk.is_object() || state->done) {
                fail("Invalid chat response from Ollama.");
                return;
            }
            if (chunk.contains("error") && chunk["error"].is_string()) {
                fail(QString::fromStdString(chunk["error"].get<std::string>()));
                return;
            }
            if (chunk.contains("done") && !chunk["done"].is_boolean()) {
                fail("Invalid chat response from Ollama.");
                return;
            }
            const bool done = chunk.value("done", false);
            if (chunk.contains("message")) {
                const auto& message = chunk["message"];
                if (!message.is_object() || !message.contains("content") ||
                    !message["content"].is_string()) {
                    fail("Invalid chat response from Ollama.");
                    return;
                }
                const auto content = message["content"].get<std::string>();
                const QString text = QString::fromUtf8(content.data(), static_cast<qsizetype>(content.size()));
                if (!text.isEmpty()) {
                    state->text += text;
                    self->m_commands->setResponseStreaming(command, state->text);
                    emit self->responseChunk(command, text);
                }
            } else if (!done) {
                fail("Invalid chat response from Ollama.");
                return;
            }
            state->done = done;
        },
        [fail](const std::string& error) { fail(QString::fromStdString(error)); });
}

} // namespace magneto
