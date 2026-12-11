#include "CommandListModel.h"

namespace magneto {

CommandListModel::CommandListModel(QObject* parent) : QAbstractListModel(parent) {}

int CommandListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_commands.size());
}

QVariant CommandListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const auto& command = m_commands[static_cast<std::size_t>(index.row())];
    if (role == TextRole)
        return command.text;
    if (role == StatusRole) {
        if (!command.error.isEmpty())
            return "Failed: " + command.error;
        if (command.interrupted)
            return command.pending ? "Interrupted (transcribing...)" : "Interrupted";
        if (!command.ended)
            return "Listening";
        if (command.pending)
            return "Transcribing...";
        return command.text.isEmpty() ? "No speech recognized" : "Complete";
    }
    return {};
}

QHash<int, QByteArray> CommandListModel::roleNames() const {
    return {{TextRole, "commandText"}, {StatusRole, "commandState"}};
}

void CommandListModel::clear() {
    beginResetModel();
    m_commands.clear();
    endResetModel();
}

int CommandListModel::startCommand() {
    const int row = rowCount();
    beginInsertRows({}, row, row);
    m_commands.emplace_back();
    endInsertRows();
    return row;
}

void CommandListModel::changed(int command, const QList<int>& roles) {
    const auto item = index(command, 0);
    emit dataChanged(item, item, roles);
}

void CommandListModel::segmentQueued(int command) {
    ++m_commands.at(static_cast<std::size_t>(command)).pending;
    changed(command, {StatusRole});
}

void CommandListModel::segmentReady(int command, const QString& text) {
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    if (entry.pending <= 0)
        qFatal("Received a transcription for a command without a pending segment");
    --entry.pending;
    if (!text.isEmpty()) {
        if (!entry.text.isEmpty())
            entry.text += ' ';
        entry.text += text;
    }
    changed(command, {TextRole, StatusRole});
}

void CommandListModel::endCommand(int command, bool interrupted) {
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    entry.ended = true;
    entry.interrupted = interrupted;
    changed(command, {StatusRole});
}

void CommandListModel::segmentRejected(int command, const QString& error) {
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    if (entry.pending <= 0)
        qFatal("Rejected a transcription without a pending segment");
    --entry.pending;
    entry.error = error;
    changed(command, {StatusRole});
}

void CommandListModel::failPending(const QString& error) {
    for (int i = 0; i < rowCount(); ++i) {
        auto& entry = m_commands[static_cast<std::size_t>(i)];
        if (entry.pending > 0) {
            entry.pending = 0;
            entry.error = error;
            changed(i, {StatusRole});
        }
    }
}

} // namespace magneto
