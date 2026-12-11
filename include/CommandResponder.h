#pragma once

#include <QObject>
#include <QString>
#include <cstdint>

namespace magneto {

class CommandListModel;
class OllamaClient;

class CommandResponder : public QObject {
    Q_OBJECT
public:
    CommandResponder(CommandListModel* commands, OllamaClient* client,
                     const QString& model, QObject* parent = nullptr);

private:
    void submit(int command, const QString& text);

    CommandListModel* m_commands;
    OllamaClient* m_client;
    QString m_model;
    std::uint64_t m_generation = 0;
};

} // namespace magneto
