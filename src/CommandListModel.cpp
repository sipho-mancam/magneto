#include "CommandListModel.h"
#include <QRegularExpression>
#include <algorithm>

namespace {

QString withoutAnnotations(const QString& text, bool finished) {
    QString result;
    for (qsizetype i = 0; i < text.size();) {
        const QChar opening = text[i];
        if (opening != '(' && opening != '[') {
            result += opening;
            ++i;
            continue;
        }

        std::vector<QChar> closing{opening == '(' ? QChar(')') : QChar(']')};
        qsizetype end = i + 1;
        for (; end < text.size() && !closing.empty(); ++end) {
            const QChar ch = text[end];
            if (ch == '(' || ch == '[')
                closing.push_back(ch == '(' ? QChar(')') : QChar(']'));
            else if (ch == closing.back())
                closing.pop_back();
        }
        if (!closing.empty()) {
            if (finished)
                result += text.mid(i);
            break;
        }
        if (!result.isEmpty() && end < text.size() &&
            result.back().isLetterOrNumber() && text[end].isLetterOrNumber())
            result += ' ';
        i = end;
    }
    result = result.simplified();
    static const QRegularExpression beforePunctuation("\\s+(?=[,.;:!?])");
    result.remove(beforePunctuation);
    return result;
}

bool hasSpeech(const QString& text) {
    return std::any_of(text.cbegin(), text.cend(), [](QChar ch) { return ch.isLetterOrNumber(); });
}

}

namespace magneto {

CommandListModel::CommandListModel(QObject* parent) : QAbstractListModel(parent) {}

int CommandListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_visibleCommands.size());
}

QVariant CommandListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const auto& command = m_commands[static_cast<std::size_t>(m_visibleCommands[static_cast<std::size_t>(index.row())])];
    if (role == TextRole)
        return command.text;
    if (role == ResponseRole)
        return command.response;
    if (role == ResponseStateRole)
        return command.responseState;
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
    return {{TextRole, "commandText"}, {StatusRole, "commandState"},
            {ResponseRole, "responseText"}, {ResponseStateRole, "responseState"}};
}

QString CommandListModel::latestCommand() const {
    for (auto it = m_visibleCommands.rbegin(); it != m_visibleCommands.rend(); ++it) {
        const auto& text = m_commands[static_cast<std::size_t>(*it)].text;
        if (hasSpeech(text))
            return text;
    }
    return {};
}

void CommandListModel::clear() {
    const bool hadCommand = !latestCommand().isEmpty();
    beginResetModel();
    m_commands.clear();
    m_visibleCommands.clear();
    endResetModel();
    if (hadCommand)
        emit latestCommandChanged();
}

int CommandListModel::startCommand() {
    const int row = rowCount();
    const int command = static_cast<int>(m_commands.size());
    beginInsertRows({}, row, row);
    m_commands.emplace_back();
    m_visibleCommands.push_back(command);
    endInsertRows();
    return command;
}

void CommandListModel::changed(int command) {
    const QString previousLatest = latestCommand();
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    const bool finished = entry.ended && entry.pending == 0;
    entry.text = withoutAnnotations(entry.rawText, finished);
    const auto visible = std::find(m_visibleCommands.begin(), m_visibleCommands.end(), command);
    if (visible == m_visibleCommands.end())
        return;
    const int row = static_cast<int>(std::distance(m_visibleCommands.begin(), visible));
    if (finished && entry.error.isEmpty() && !hasSpeech(entry.text)) {
        beginRemoveRows({}, row, row);
        m_visibleCommands.erase(visible);
        endRemoveRows();
    } else {
        const auto item = index(row, 0);
        emit dataChanged(item, item, {TextRole, StatusRole});
        if (finished && !entry.interrupted && entry.error.isEmpty() &&
            hasSpeech(entry.text) && !entry.submitted) {
            entry.submitted = true;
            emit commandReady(command, entry.text);
        }
    }
    if (previousLatest != latestCommand())
        emit latestCommandChanged();
}

void CommandListModel::segmentQueued(int command) {
    ++m_commands.at(static_cast<std::size_t>(command)).pending;
    changed(command);
}

void CommandListModel::segmentReady(int command, const QString& text) {
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    if (entry.pending <= 0)
        qFatal("Received a transcription for a command without a pending segment");
    --entry.pending;
    if (!text.isEmpty()) {
        if (!entry.rawText.isEmpty())
            entry.rawText += ' ';
        entry.rawText += text;
    }
    changed(command);
}

void CommandListModel::endCommand(int command, bool interrupted) {
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    entry.ended = true;
    entry.interrupted = interrupted;
    changed(command);
}

void CommandListModel::segmentRejected(int command, const QString& error) {
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    if (entry.pending <= 0)
        qFatal("Rejected a transcription without a pending segment");
    --entry.pending;
    entry.error = error;
    changed(command);
}

void CommandListModel::failPending(const QString& error) {
    for (int i = 0; i < static_cast<int>(m_commands.size()); ++i) {
        auto& entry = m_commands[static_cast<std::size_t>(i)];
        if (entry.pending > 0) {
            entry.pending = 0;
            entry.error = error;
            changed(i);
        }
    }
}

void CommandListModel::setResponsePending(int command) {
    updateResponse(command, {}, "Waiting for Ollama...");
}

void CommandListModel::setResponseStreaming(int command, const QString& response) {
    updateResponse(command, response, "Receiving response...");
}

void CommandListModel::setResponse(int command, const QString& response) {
    updateResponse(command, response, "Response");
}

void CommandListModel::setResponseError(int command, const QString& error) {
    const auto& entry = m_commands.at(static_cast<std::size_t>(command));
    const QString response = entry.response.isEmpty() ? error : entry.response + "\n\n" + error;
    updateResponse(command, response, "Ollama error");
}

void CommandListModel::updateResponse(int command, const QString& response, const QString& state) {
    auto& entry = m_commands.at(static_cast<std::size_t>(command));
    entry.response = response;
    entry.responseState = state;
    const auto visible = std::find(m_visibleCommands.begin(), m_visibleCommands.end(), command);
    if (visible != m_visibleCommands.end()) {
        const auto item = index(static_cast<int>(std::distance(m_visibleCommands.begin(), visible)), 0);
        emit dataChanged(item, item, {ResponseRole, ResponseStateRole});
    }
}

} // namespace magneto
