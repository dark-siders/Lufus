//--- Привилегированный процесс: pkexec + JSON через stdin/stdout ---
#include "core/RootAuthority.h"

#include "core/ErrorLog.h"
#include "core/IsoWriter.h"
#include "core/Job.h"
#include "core/Progress.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QProcessEnvironment>
#include <QStandardPaths>

#include <unistd.h>

namespace lufus {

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

void RootAuthority::start(const WriteJob &job, LaunchMode mode)
{
    m_job = job;
    m_launchMode = mode;
    m_cancelled = false;
    m_resultEmitted = false;
    m_processFinishedEmitted = false;
    m_outputBuffer.clear();
    setupProcess();
    sendJob();
}

void RootAuthority::cancel()
{
    if (m_cancelled) {
        return;
    }
    m_cancelled = true;

    if (m_process && m_process->state() == QProcess::Running) {
        //--- Воркер читает первую строку как задание и дальше ждёт "cancel" ---
        m_process->write("cancel\n");
        m_process->waitForBytesWritten(1000);
    }
}

void RootAuthority::emitFinishedOnce(const QString &error, quint64 bytesWritten, bool cancelled)
{
    if (m_resultEmitted) {
        return;
    }
    m_resultEmitted = true;

    IsoWriter::Result result;
    result.ok = error.isEmpty();
    result.error = error;
    result.bytesWritten = bytesWritten;
    result.cancelled = cancelled;

    emit finished(error, result, bytesWritten);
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
    //--- Каналы раздельные: pkexec и polkit пишут в stderr, и при объединении
    //     их вывод портил бы разбор JSON-отчётов воркера ---
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, &RootAuthority::readOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &RootAuthority::readErrorOutput);

    connect(m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        //--- Код выхода нужен CLI даже если воркер уже прислал done/error:
        //    отдаём его до проверки m_resultEmitted ---
        if (!m_processFinishedEmitted) {
            m_processFinishedEmitted = true;
            emit processFinished(exitCode, status == QProcess::CrashExit);
        }
        //--- Последняя строка могла прийти без завершающего \n ---
        if (!m_outputBuffer.isEmpty()) {
            processOutputLine(m_outputBuffer);
            m_outputBuffer.clear();
        }
        // Если воркер уже отчитался через "done"/"error", повторно не сообщаем.
        if (m_resultEmitted) {
            return;
        }
        if (m_cancelled) {
            emitFinishedOnce(tr("Write cancelled"), 0, true);
            return;
        }
        if (status == QProcess::CrashExit) {
            emitFinishedOnce(tr("Privileged process crashed"), 0);
            return;
        }
        emitFinishedOnce(tr("Process finished with exit code %1").arg(exitCode), 0);
    });

    connect(m_process, QOverload<QProcess::ProcessError>::of(&QProcess::errorOccurred),
            this, [this](QProcess::ProcessError error) {
        //--- Ошибка запуска: сообщаем один раз, дальше всё равно придёт finished ---
        if (error == QProcess::FailedToStart) {
            //--- При FailedToStart QProcess не шлёт finished: CLI иначе ждал бы
            //    вечно, потому что finish-сигнал ему нужен для выхода из цикла ---
            if (!m_processFinishedEmitted) {
                m_processFinishedEmitted = true;
                emit processFinished(-1, true);
            }
            emitFinishedOnce(tr("Failed to launch the privileged worker: %1").arg(m_process->errorString()), 0);
        } else {
            emitFinishedOnce(tr("Process error: %1").arg(m_process->errorString()), 0);
        }
    });

    const QString program = m_launchMode == LaunchMode::Direct ? applicationPath()
                                                                : pkexecPath();
    QStringList arguments;

    if (m_launchMode == LaunchMode::Pkexec) {
        arguments << QStringLiteral("--disable-internal-agent");
    } else {
        //--- Прямой запуск от root: pkexec не нужен. PKEXEC_UID воркер
        //    использует как «владелец» временного WIM; при прямом запуске
        //    владелец — сам root (euid), иначе isTrustedStagedWim отверг бы
        //    подготовленный образ и распаковывал бы его заново. ---
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("PKEXEC_UID"),
                           QString::number(static_cast<qulonglong>(::geteuid())));
        m_process->setProcessEnvironment(environment);
    }

    //--- Воркер запускается тем же бинарём, что и GUI: pkexec спрашивает
    //     политику по пути исполняемого файла, а он должен совпадать с
    //     .policy (exec.path). ---
    arguments << applicationPath()
              << QStringLiteral("--privileged-worker");

    //--- pkexec чистит окружение, поэтому каталог журнала передаём явным
    //     аргументом: без него воркер под root писал бы в /root/.local/share,
    //     куда пользователь доступ не имеет и откуда дамп прочитать нельзя ---
    const QString logDirectory = ErrorLog::logDirectory();
    if (!logDirectory.isEmpty()) {
        arguments << QStringLiteral("--log-dir") << logDirectory;
    }

    //--- PATH тоже передаём явно: воркеру нужны утилиты из окружения GUI
    //     (bsdtar, 7z, wimlib-imagex, reged), а pkexec запускает процесс
    //     с собственным чистым PATH, где их нет ---
    const QByteArray workerPath = qgetenv("PATH");
    if (!workerPath.isEmpty()) {
        arguments << QStringLiteral("--worker-path") << QString::fromLocal8Bit(workerPath);
    }

    m_process->start(program, arguments);
    if (!m_process->waitForStarted(10000)) {
        emitFinishedOnce(tr("Failed to launch the privileged worker: %1").arg(m_process->errorString()), 0);
    }
}

void RootAuthority::sendJob()
{
    if (!m_process || m_process->state() != QProcess::Running) {
        emitFinishedOnce(tr("Process is not running"), 0);
        return;
    }

    //--- stdin не закрываем: по нему же пойдёт команда отмены ---
    const QString json = m_job.toJson();
    m_process->write(json.toUtf8());
    m_process->write("\n");
    m_process->waitForBytesWritten(5000);
}

void RootAuthority::readErrorOutput()
{
    if (!m_process) return;

    //--- stderr воркера и сообщения polkit показываем в журнале как есть ---
    const QString text = QString::fromUtf8(m_process->readAllStandardError()).trimmed();
    if (!text.isEmpty()) {
        for (const QString &line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            emit logMessage(line.trimmed());
        }
    }
}

void RootAuthority::readOutput()
{
    if (!m_process) return;

    //--- Строка JSON может разорваться границей readyRead: дописываем хвост
    //     в буфер и обрабатываем только завершённые (по \n) строки ---
    m_outputBuffer += m_process->readAllStandardOutput();

    qsizetype newline = -1;
    while ((newline = m_outputBuffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_outputBuffer.left(newline);
        m_outputBuffer.remove(0, newline + 1);
        processOutputLine(line);
    }
}

void RootAuthority::processOutputLine(const QByteArray &rawLine)
{
    const QString line = QString::fromUtf8(rawLine);
    if (line.trimmed().isEmpty()) return;

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(line.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        emit logMessage(tr("Invalid JSON from worker: %1").arg(line));
        return;
    }

    parseEvent(doc.object());
}

void RootAuthority::parseEvent(const QJsonObject &event)
{
    //--- Сырое событие — подписчикам CLI; GUI его не слушает и работает
    //    через progress/logMessage/finished, как раньше ---
    emit workerEvent(event);

    const QString type = event.value(QStringLiteral("event")).toString();

    if (type == QStringLiteral("progress")) {
        writeStageFromJson(event);
    } else if (type == QStringLiteral("log")) {
        const QString msg = event.value(QStringLiteral("message")).toString();
        emit logMessage(msg);
    } else if (type == QStringLiteral("done")) {
        const QString error = event.value(QStringLiteral("message")).toString();
        const quint64 written = static_cast<quint64>(event.value(QStringLiteral("written")).toDouble(0));
        emitFinishedOnce(error, written);
    } else if (type == QStringLiteral("error")) {
        const QString error = event.value(QStringLiteral("message")).toString();
        emitFinishedOnce(error, 0);
    } else if (type == QStringLiteral("unsupported")) {
        const QString msg = event.value(QStringLiteral("message")).toString();
        emitFinishedOnce(msg, 0);
    } else if (type == QStringLiteral("cancelled")) {
        const quint64 written = static_cast<quint64>(event.value(QStringLiteral("written")).toDouble(0));
        emitFinishedOnce(tr("Write cancelled"), written, true);
    } else {
        emit logMessage(tr("Unknown event type: %1").arg(type));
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

  //--- ISO шлёт проценты (вехи IsoWriter), DD — байты; поле percent есть не
  //    всегда, тогда полоса считается из done/total в ProgressPanel ---
  if (event.contains(QStringLiteral("percent"))) {
    p.percent = event.value(QStringLiteral("percent")).toInt(-1);
  }

    const QString stageStr = event.value(QStringLiteral("stage")).toString();
    if (stageStr == QStringLiteral("analysing")) p.stage = WriteStage::Analysing;
    else if (stageStr == QStringLiteral("unmounting")) p.stage = WriteStage::Unmounting;
    else if (stageStr == QStringLiteral("partition_table")) p.stage = WriteStage::WritingPartitionTable;
    else if (stageStr == QStringLiteral("filesystem")) p.stage = WriteStage::WritingFilesystem;
    else if (stageStr == QStringLiteral("mounting")) p.stage = WriteStage::Mounting;
    else if (stageStr == QStringLiteral("copying")) p.stage = WriteStage::CopyingFiles;
    else if (stageStr == QStringLiteral("writing")) p.stage = WriteStage::Writing;
    else if (stageStr == QStringLiteral("wiping")) p.stage = WriteStage::Wiping;
    else if (stageStr == QStringLiteral("erasing")) p.stage = WriteStage::Erasing;
    else if (stageStr == QStringLiteral("verifying")) p.stage = WriteStage::Verifying;
    else if (stageStr == QStringLiteral("finalising")) p.stage = WriteStage::Finalising;
    else if (stageStr == QStringLiteral("done")) p.stage = WriteStage::Done;
    else if (stageStr == QStringLiteral("cancelled")) p.stage = WriteStage::Cancelled;
    else if (stageStr == QStringLiteral("failed")) p.stage = WriteStage::Failed;

    emit progress(p);
}

} // namespace lufus