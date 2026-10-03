//--- Поток выполнения записи: этапы, прогресс, отмена ---
#pragma once

#include "core/IsoWriter.h"
#include "core/Job.h"
#include "core/Progress.h"
#include "core/RawWriter.h"

#include <QObject>
#include <QThread>

namespace lufsus {

class WriteWorker : public QObject
{
    Q_OBJECT

public:
    explicit WriteWorker(QObject *parent = nullptr);

    /// Запустить запись в отдельном потоке (перемещается в QThread)
    void start(const WriteJob &job);

    /// Отменить текущую операцию
    void cancel();

signals:
    void progress(const Progress &progress);
    void logMessage(const QString &message);
    void finished(const QString &error, const IsoWriter::Result &result, quint64 bytesWritten);

private:
    WriteJob m_job;
    bool m_cancelled = false;

    void runIso();
    void runDdRaw();
    void emitProgress(const Progress &p);
    void checkCancelled();

    // Для совместимости с callback-стилем IsoWriter/RawWriter
    struct CallbackContext {
        WriteWorker *self = nullptr;
    };
};

} // namespace lufsus