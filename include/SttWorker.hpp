#pragma once

#include <QString>
#include <QObject>
#include <memory>
#include <vector>

struct whisper_context;

class SttWorker : public QObject {
public:
    explicit SttWorker(const QString& modelPath);
    bool transcribe(const std::vector<float>& audio, QString& text, QString& error);

private:
    QString m_modelPath;
    std::unique_ptr<whisper_context, void(*)(whisper_context*)> m_context;
};
