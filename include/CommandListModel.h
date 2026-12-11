#pragma once

#include <QAbstractListModel>
#include <QString>
#include <vector>

namespace magneto {

class CommandListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role { TextRole = Qt::UserRole + 1, StatusRole, ResponseRole, ResponseStateRole };
    explicit CommandListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void clear();
    int startCommand(); // Returns a stable command ID, not a visible row.
    void segmentQueued(int command);
    void segmentReady(int command, const QString& text);
    void segmentRejected(int command, const QString& error);
    void endCommand(int command, bool interrupted);
    void failPending(const QString& error);
    void setResponsePending(int command);
    void setResponse(int command, const QString& response);
    void setResponseError(int command, const QString& error);

signals:
    void commandReady(int command, const QString& text);

private:
    struct Command {
        QString rawText;
        QString text;
        QString error;
        QString response;
        QString responseState;
        int pending = 0;
        bool ended = false;
        bool interrupted = false;
        bool submitted = false;
    };
    void changed(int command);
    void updateResponse(int command, const QString& response, const QString& state);
    std::vector<Command> m_commands;
    std::vector<int> m_visibleCommands;
};

} // namespace magneto
