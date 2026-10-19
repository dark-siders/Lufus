//--- Привилегированный процесс: pkexec + JSON через stdin/stdout ---
#pragma once

#include "core/Job.h"
#include "core/Progress.h"
#include "core/IsoWriter.h"

#include <QObject>
#include <QProcess>
#include <QThread>

namespace lufsus {

class RootAuthority : public QObject
{
    Q_OBJECT

public:
    explicit RootAuthority(QObject *parent = nullptr);
    ~RootAuthority();

    /// Запустить запись через pkexec
    void start(const WriteJob &job);

    /// Отменить текущую операцию
    void cancel();

    /// Получить бинарный путь текущего приложения
    static QString applicationPath();

signals:
    void progress(const Progress &progress);
    void logMessage(const QString &message);
    void finished(const QString &error, const IsoWriter::Result &result, quint64 bytesWritten);

private:
    QProcess *m_process = nullptr;
    WriteJob m_job;
    bool m_cancelled = false;
    /// Итог отдаётся ровно один раз: иначе успешный "done" дублировался бы
    /// сигналом об ошибке при завершении процесса.
    bool m_resultEmitted = false;

    void setupProcess();
    void sendJob();
    void readOutput();
    void readErrorOutput();
    void emitFinishedOnce(const QString &error, quint64 bytesWritten, bool cancelled = false);
    void parseEvent(const QJsonObject &event);
    void writeStageFromJson(const QJsonObject &event);

    static QString pkexecPath();
};

} // namespace lufsus