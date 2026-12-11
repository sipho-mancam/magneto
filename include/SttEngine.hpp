#pragma once

#include <QObject>
#include <QString>
#include <deque>
#include <vector>

class QThread;
class SttWorker;

class SttEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString transcription READ transcription NOTIFY transcriptionChanged)
    Q_PROPERTY(bool liveTranscript READ liveTranscript NOTIFY liveTranscriptChanged)
    Q_PROPERTY(bool processing READ processing NOTIFY processingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit SttEngine(const QString& modelPath, QObject* parent = nullptr);
    ~SttEngine() override;

    QString transcription() const { return m_transcription; }
    bool liveTranscript() const { return m_liveTranscript; }
    bool processing() const { return m_processing; }
    QString error() const { return m_error; }
    void transcribe(const std::vector<float>& audio);
    bool beginLive();
    bool transcribeLive(std::vector<float> audio, int command = -1);
    void endLive();

signals:
    void transcriptionChanged();
    void liveTranscriptChanged();
    void processingChanged();
    void errorChanged();
    void errorOccurred(const QString& error);
    void liveSegmentReady(int command, const QString& text);
    void liveQueueFailed(const QString& error);

private:
    struct Job {
        std::vector<float> audio;
        bool append;
        int command;
    };
    void processNext();
    void setError(const QString& error);
    void setLiveTranscript(bool live);

    QString m_modelPath;
    QString m_transcription;
    QString m_error;
    bool m_processing = false;
    bool m_live = false;
    bool m_liveTranscript = false;
    std::size_t m_queuedSamples = 0;
    std::deque<Job> m_jobs;
    QThread* m_workerThread = nullptr;
    SttWorker* m_worker = nullptr;
};
