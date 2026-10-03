//--- Привилегированный процесс: pkexec + JSON через stdin/stdout ---
#include "core/RootAuthority.h"

#include "core/IsoWriter.h"
#include "core/Job.h"
#include "core/Progress.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStandardPaths>
#include <QTextStream>

namespace lufsus {

RootAuthority::RootAuthority(QObject *parent)
    : QObject(parent)
{
}

RootAuthority::~RootAuthority()
{
    if (m_process) {
        if (m_process->state() == QProcess::Running) {
            m_process->kill();
            m_process->waitForFinished(3000);
        }
        delete m_process;
    }
}

void RootAuthority::start(const WriteJob &job)
{
    m_job = job;
    m_cancelled = false;
    setupProcess();
    sendJob();
}

void RootAuthority::cancel()
{
    m_cancelled = true;
    if (m_process && m_process->state() == QProcess::Running) {
        // Отправляем сигнал отмены через закрытие stdin или отдельный механизм
        m_process->closeWriteChannel();
    }
}

QString RootAuthority::applicationPath()
{
    return QCoreApplication::applicationFilePath();
}

QString RootAuthority::pkexecPath()
{
    const QString path = QStandardPaths::findExecutable(QStringLiteral("pkexec"));
    return path.isEmpty() ? QStringLiteral("/usr/bin/pkexec") : path;
}

void RootAuthority::setupProcess()
{
    if (m_process) {
        delete m_process;
    }
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, &RootAuthority::readOutput);
    connect(m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus) {
        if (!m_cancelled) {
            emit finished(tr("Процесс завершён с кодом %1").arg(exitCode), IsoWriter::Result{}, 0);
        }
    });
    connect(m_process, QOverload<QProcess::ProcessError>::of(&QProcess::errorOccurred),
            this, [this](QProcess::ProcessError error) {
        emit finished(tr("Ошибка процесса: %1").arg(error), IsoWriter::Result{}, 0);
    });

    const QString program = pkexecPath();
    const QStringList arguments = {
        QStringLiteral("--disable-internal-agent"),
        applicationPath(),
        QStringLiteral("--privileged-worker")
    };

    m_process->start(program, arguments);
    if (!m_process->waitForStarted(10000)) {
        emit finished(tr("Не удалось запустить pkexec: %1").arg(m_process->errorString()),
                      IsoWriter::Result{}, 0);
        return;
    }
}

void RootAuthority::sendJob()
{
    if (!m_process || m_process->state() != QProcess::Running) {
        emit finished(tr("Процесс не запущен"), IsoWriter::Result{}, 0);
        return;
    }

    const QString json = m_job.toJson();
    m_process->write(json.toUtf8());
    m_process->write("\n");
    m_process->closeWriteChannel(); // Задание отправлено, больше не пишем
}

void RootAuthority::readOutput()
{
    if (!m_process) return;

    QTextStream stream(m_process);
    stream.setEncoding(QStringConverter::Utf8);

    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        if (line.trimmed().isEmpty()) continue;

        QJsonParseError parseError{};
        const QJsonDocument doc = QJsonDocument::fromJson(line.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            emit logMessage(tr("Невалидный JSON от воркера: %1").arg(line));
            continue;
        }

        parseEvent(doc.object());
    }
}

void RootAuthority::parseEvent(const QJsonObject &event)
{
    const QString type = event.value(QStringLiteral("event")).toString();

    if (type == QStringLiteral("progress")) {
        writeStageFromJson(event);
    } else if (type == QStringLiteral("log")) {
        const QString msg = event.value(QStringLiteral("message")).toString();
        emit logMessage(msg);
    } else if (type == QStringLiteral("done")) {
        const QString error = event.value(QStringLiteral("message")).toString();
        const quint64 written = static_cast<quint64>(event.value(QStringLiteral("written")).toDouble(0));
        IsoWriter::Result result;
        result.ok = true;
        result.bytesWritten = written;
        emit finished(error.isEmpty() ? QString() : error, IsoWriter::Result{}, written);
    } else if (type == QStringLiteral("error")) {
        const QString error = event.value(QStringLiteral("message")).toString();
        emit finished(error, IsoWriter::Result{}, 0);
    } else if (type == QStringLiteral("unsupported")) {
        const QString msg = event.value(QStringLiteral("message")).toString();
        emit finished(msg, IsoWriter::Result{}, 0);
    } else {
        emit logMessage(tr("Неизвестный тип события: %1").arg(type));
    }
}

void RootAuthority::writeStageFromJson(const QJsonObject &event)
{
    Progress p;
    p.stage = WriteStage::Idle;
    p.bytesDone = static_cast<quint64>(event.value(QStringLiteral("done")).toDouble(0));
    p.bytesTotal = static_cast<quint64>(event.value(QStringLiteral("total")).toDouble(0));
    p.speedBytesPerSecond = static_cast<quint64>(event.value(QStringLiteral("speed")).toDouble(0));
    p.message = event.value(QStringLiteral("message")).toString();

    const QString stageStr = event.value(QStringLiteral("stage")).toString();
    if (stageStr == QStringLiteral("analysing")) p.stage = WriteStage::Analysing;
    else if (stageStr == QStringLiteral("unmounting")) p.stage = WriteStage::Unmounting;
    else if (stageStr == QStringLiteral("partition_table")) p.stage = WriteStage::WritingPartitionTable;
    else if (stageStr == QStringLiteral("filesystem")) p.stage = WriteStage::WritingFilesystem;
    else if (stageStr == QStringLiteral("copying")) p.stage = WriteStage::CopyingFiles;
    else if (stageStr == QStringLiteral("writing")) p.stage = WriteStage::Writing;
    else if (stageStr == QStringLiteral("verifying")) p.stage = WriteStage::Verifying;
    else if (stageStr == QStringLiteral("finalising")) p.stage = WriteStage::Finalising;
    else if (stageStr == QStringLiteral("done")) p.stage = WriteStage::Done;
    else if (stageStr == QStringLiteral("cancelled")) p.stage = WriteStage::Cancelled;
    else if (stageStr == QStringLiteral("failed")) p.stage = WriteStage::Failed;

    emit progress(p);
}

} // namespace lufsus