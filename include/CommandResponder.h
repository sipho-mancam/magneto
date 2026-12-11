#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <cstdint>

namespace magneto {

class CommandListModel;
class OllamaClient;

class CommandResponder : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool streaming READ streaming NOTIFY streamingChanged)
public:
    CommandResponder(CommandListModel* commands, OllamaClient* client,
                     const QString& model, QObject* parent = nullptr);
    bool streaming() const { return !m_active.isEmpty(); }

signals:
    void streamingChanged();
    void responseStarted(int command);
    void responseChunk(int command, const QString& text);
    void responseFinished(int command);
    void responseFailed(int command);
    void responsesReset();

private:
    void submit(int command, const QString& text);
    void finish(int command);

    CommandListModel* m_commands;
    OllamaClient* m_client;
    QString m_model;
    QSet<int> m_active;
    std::uint64_t m_generation = 0;
};

} // namespace magneto
