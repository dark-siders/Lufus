//--- Полный CLI-режим записи: задание, проверки, прогресс без GUI ---
#pragma once

#include "cli/CliOptions.h"
#include "core/DeviceInfo.h"
#include "core/SystemDiskFilter.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>

#include <signal.h>

#include <atomic>
#include <memory>

class QTemporaryDir;
class QTimer;

namespace lufus {

class RootAuthority;
struct WriteJob;
struct WindowsImageInfo;
struct WimImageInfo;

/// Выполняет запись по опциям командной строки.
///
/// Разделение простое: CliOptions разбирает и проверяет аргументы, CliRunner
/// готовит WriteJob (образ, устройство, Windows-план, временный WIM), затем
/// запускает тот же привилегированный воркер, что и GUI, и печатает события.
class CliRunner : public QObject
{
    Q_OBJECT

public:
    explicit CliRunner(const CliOptions &options, QObject *parent = nullptr);
    ~CliRunner() override;

    /// Выполнить всё и вернуть код выхода процесса (0, 1, 2, 3, 4, 5, 130).
    int run();

private:
    int runInternal();
    int probeDevice();
    int prepare(WriteJob *job, QString *error);
    int prepareWindows(WriteJob *job, const WindowsImageInfo &info, QString *error);
    int prepareWindowsToGo(WriteJob *job, const WindowsImageInfo &info, QString *error);
    int confirmWrite(const WriteJob &job);
    int execute(const WriteJob &job);
    int reportResult();

    void printPlan(const WriteJob &job);
    void printEditions();
    void printInfo(const QString &message);
    void printWarning(const QString &message);
    void printError(const QString &message, int code);
    void printJson(const QJsonObject &event);
    void printProgress(const QJsonObject &event);
    void finishProgressLine();

    int stageWindowsImage(const WindowsImageInfo &info, QString *error);
    QString findStagingParent(quint64 needed, QString *error) const;
    QString validateCluster(FileSystemKind kind, quint32 clusterSize, quint32 sectorSize) const;
    bool cancelled() const;

    void installSignalHandlers();
    void restoreSignalHandlers();

    CliOptions m_options;
    DeviceInfo m_device;
    DeviceAssessment m_assessment;
    RootAuthority *m_authority = nullptr;
    QTimer *m_cancelTimer = nullptr;
    struct sigaction m_oldInt {};
    struct sigaction m_oldTerm {};
    bool m_handlersInstalled = false;

    std::atomic<bool> m_cancelRequested{false};
    bool m_signalled = false;
    std::unique_ptr<QTemporaryDir> m_staging;
    QString m_stagedWimPath;
    QList<WimImageInfo> m_editions;
    bool m_editionsListed = false;

    bool m_progressActive = false;
    int m_lastProgressWidth = 0;
    QElapsedTimer m_progressTimer;
    QString m_lastStage;

    QJsonObject m_finalEvent;
    QString m_fallbackError;
    quint64 m_fallbackWritten = 0;
    bool m_sawTerminalEvent = false;
    bool m_cancelled = false;
    bool m_processCrashed = false;
    int m_workerExitCode = -1;
};

} // namespace lufus
