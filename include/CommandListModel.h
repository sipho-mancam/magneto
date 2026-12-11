#pragma once

#include <QAbstractListModel>
#include <QString>
#include <vector>

namespace magneto {

class CommandListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role { TextRole = Qt::UserRole + 1, StatusRole };
    explicit CommandListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void clear();
    int startCommand();
    void segmentQueued(int command);
    void segmentReady(int command, const QString& text);
    void segmentRejected(int command, const QString& error);
    void endCommand(int command, bool interrupted);
    void failPending(const QString& error);

private:
    struct Command {
        QString text;
        QString error;
        int pending = 0;
        bool ended = false;
        bool interrupted = false;
    };
    void changed(int command, const QList<int>& roles);
    std::vector<Command> m_commands;
};

} // namespace magneto
