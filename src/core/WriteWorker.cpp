//--- Поток выполнения записи: этапы, прогресс, отмена ---
#include "core/WriteWorker.h"

#include "core/IsoWriter.h"
#include "core/Progress.h"
#include "core/RawWriter.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

namespace lufsus {

WriteWorker::WriteWorker(QObject *parent)
    : QObject(parent)
{
}

void WriteWorker::start(const WriteJob &job)
{
    m_job = job;
    m_cancelled = false;

    //--- runIso()/runDdRaw() сами испускают finished, в том числе при ошибке.
    //     Дублирующий emit здесь приводил к двум срабатываниям сигнала. ---
    if (job.mode == WriteMode::Iso) {
        runIso();
    } else {
        runDdRaw();
    }
}

void WriteWorker::cancel()
{
    m_cancelled = true;
}

void WriteWorker::checkCancelled()
{
    if (m_cancelled) {
        emitProgress({WriteStage::Cancelled, 0, 0, 0, QCoreApplication::translate("lufsus::WriteWorker", "Cancelling...")});
    }
}

void WriteWorker::emitProgress(const Progress &p)
{
    emit progress(p);
}

WriteStage writeStageFromPercent(int percent)
{
    if (percent < 10) return WriteStage::Analysing;
    if (percent < 20) return WriteStage::Unmounting;
    if (percent < 30) return WriteStage::WritingPartitionTable;
    if (percent < 50) return WriteStage::WritingFilesystem;
    if (percent < 70) return WriteStage::CopyingFiles;
    if (percent < 90) return WriteStage::Mounting;
    if (percent < 95) return WriteStage::Finalising;
    return WriteStage::Done;
}

void WriteWorker::runDdRaw()
{
    QElapsedTimer timer;
    timer.start();

    RawWriter::Options options;
    options.imagePath = m_job.imagePath;
    options.devicePath = m_job.devicePath;
    options.verify = m_job.verifyAfterWrite;

    const RawWriter::Limits limits = RawWriter::checkLimits(options);
    if (!limits.error.isEmpty()) {
        emit finished(limits.error, IsoWriter::Result{}, 0);
        return;
    }

    emitProgress({WriteStage::Writing, 0, limits.imageSize, 0, tr("Writing image...")});

    const RawWriter::Result result = RawWriter::run(
        options,
        [this, &timer, &limits](quint64 done, quint64 total) {
            if (m_cancelled) return;
            const quint64 elapsed = timer.elapsed();
            const quint64 speed = (elapsed > 0) ? (done * 1000 / elapsed) : 0;
            emitProgress({WriteStage::Writing, done, total, speed, tr("Writing image...")});
        },
        [this]() { return m_cancelled; }
    );

    if (m_cancelled) {
        emit finished(tr("Cancelled by user"), IsoWriter::Result{}, result.bytesWritten);
        return;
    }

    if (options.verify) {
        emitProgress({WriteStage::Verifying, 0, limits.imageSize, 0, tr("Verifying...")});
    }

    IsoWriter::Result isoResult;
    isoResult.ok = result.error.isEmpty();
    isoResult.error = result.error;
    isoResult.bytesWritten = result.bytesWritten;

    emit finished(result.error, isoResult, result.bytesWritten);
}

void WriteWorker::runIso()
{
    emitProgress({WriteStage::Analysing, 0, 0, 0, tr("Analysing image...")});

    QString isoError;
    const IsoImageInfo info = IsoImage::inspect(m_job.imagePath, &isoError);
    if (!info.valid) {
        emit finished(isoError, IsoWriter::Result{}, 0);
        return;
    }

    const quint64 diskBytes = RawWriter::deviceSize(m_job.devicePath);
    if (diskBytes == 0) {
        emit finished(tr("Failed to determine device size"), IsoWriter::Result{}, 0);
        return;
    }

    emitProgress({WriteStage::WritingPartitionTable, 0, 0, 0, tr("Planning partition layout...")});

    IsoLayout layout = IsoLayoutPlanner::plan(m_job.scheme, m_job.target, m_job.fileSystem,
                                               m_job.clusterSize, diskBytes,
                                               IsoImage::contentBytes(info), info.bootable,
                                               info.hybrid, m_job.transformReserveBytes,
                                               m_job.volumeLabel, m_job.isWindows);

    if (!layout.ok()) {
        emit finished(layout.warnings.join(" "), IsoWriter::Result{}, 0);
        return;
    }

    const IsoWriter::Result result = IsoWriter::run(
        m_job,
        [this](const IsoWriter::Stage &stage) {
            if (m_cancelled) return;
            Progress p;
            p.stage = writeStageFromPercent(stage.percent);
            p.bytesDone = 0;
            p.bytesTotal = 0;
            p.speedBytesPerSecond = 0;
            p.message = stage.message;
            emit progress(p);
        },
        [this]() { return m_cancelled; }
    );

    if (m_cancelled) {
        emit finished(tr("Cancelled by user"), IsoWriter::Result{}, 0);
        return;
    }

    emit finished(result.error, result, result.bytesWritten);
}

} // namespace lufsus