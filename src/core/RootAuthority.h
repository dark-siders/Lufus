//--- Привилегированный процесс: pkexec + JSON через stdin/stdout ---
#pragma once

#include "core/Job.h"
#include "core/Progress.h"
#include "core/IsoWriter.h"

#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QThread>

namespace lufus {

class RootAuthority : public QObject
{
    Q_OBJECT

public:
    /// Как запускается привилегированный воркер. GUI всегда идёт через pkexec;
    /// CLI, уже запущенный от root, стартует воркер напрямую (pkexec там только
    /// добавил бы лишний слой polkit).
    enum class LaunchMode { Pkexec, Direct };

    explicit RootAuthority(QObject *parent = nullptr);
    ~RootAuthority();

    /// Запустить запись через pkexec или напрямую (LaunchMode::Direct)
    void start(const WriteJob &job, LaunchMode mode = LaunchMode::Pkexec);

    /// Отменить текущую операцию
    void cancel();

    /// Получить бинарный путь текущего приложения
    static QString applicationPath();

signals:
    void progress(const Progress &progress);
    void logMessage(const QString &message);
    void finished(const QString &error, const IsoWriter::Result &result, quint64 bytesWritten);

    /// Сырое событие воркера (progress/log/done/error/cancelled). Нужно CLI:
    /// оно печатает журнал и прогресс в собственных форматах, не теряя поля,
    /// которых нет в Progress/Result (percent, verified, written).
    void workerEvent(const QJsonObject &event);

    /// Процесс воркера завершился. В отличие от finished, приходит всегда и
    /// несёт настоящий код выхода main(), по которому CLI строит свой код.
    void processFinished(int exitCode, bool crashed);

private:
    QProcess *m_process = nullptr;
    WriteJob m_job;
    LaunchMode m_launchMode = LaunchMode::Pkexec;
    bool m_cancelled = false;
    /// Итог отдаётся ровно один раз: иначе успешный "done" дублировался бы
    /// сигналом об ошибке при завершении процесса.
    bool m_resultEmitted = false;
    /// processFinished тоже должен прийти ровно один раз: при FailedToStart
    /// QProcess не шлёт finished, поэтому сигнал дублируется из errorOccurred.
    bool m_processFinishedEmitted = false;
    /// Незавершённая строка stdout между readyRead: без неё JSON, разорванный
    /// границей чтения, превращался бы в "Invalid JSON" и терялся бы хвост
    QByteArray m_outputBuffer;

    void setupProcess();
    void sendJob();
    void readOutput();
    void readErrorOutput();
    void emitFinishedOnce(const QString &error, quint64 bytesWritten, bool cancelled = false);
    void parseEvent(const QJsonObject &event);
    void processOutputLine(const QByteArray &line);
    void writeStageFromJson(const QJsonObject &event);

    static QString pkexecPath();
};

} // namespace lufus