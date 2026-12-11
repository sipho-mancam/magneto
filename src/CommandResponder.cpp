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
    connect(m_commands, &QAbstractItemModel::modelReset, this, [this]() { ++m_generation; });
}

void CommandResponder::submit(int command, const QString& text) {
    m_commands->setResponsePending(command);
    const auto generation = m_generation;
    const QPointer<CommandResponder> self(this);
    const auto fail = [self, generation, command](const QString& error) {
        if (!self || generation != self->m_generation)
            return;
        spdlog::error("Ollama: {}", error.toStdString());
        self->m_commands->setResponseError(command, error);
    };

    OllamaClient::JSON messages = OllamaClient::JSON::array({
        {{"role", "user"}, {"content", text.toUtf8().toStdString()}}
    });
    m_client->chat(m_model.toStdString(), messages, false,
        [self, generation, command, fail](const OllamaClient::JSON& response) {
            if (!self || generation != self->m_generation)
                return;
            if (response.contains("error") && response["error"].is_string()) {
                fail(QString::fromStdString(response["error"].get<std::string>()));
                return;
            }
            if (!response.contains("message") || !response["message"].is_object() ||
                !response["message"].contains("content") || !response["message"]["content"].is_string()) {
                fail("Invalid chat response from Ollama.");
                return;
            }
            const auto content = response["message"]["content"].get<std::string>();
            const QString result = QString::fromUtf8(content.data(), static_cast<qsizetype>(content.size()));
            if (result.trimmed().isEmpty()) {
                fail("Ollama returned an empty response.");
                return;
            }
            self->m_commands->setResponse(command, result);
        }, nullptr,
        [fail](const std::string& error) { fail(QString::fromStdString(error)); });
}

} // namespace magneto
