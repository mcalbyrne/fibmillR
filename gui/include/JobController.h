#ifndef JOBCONTROLLER_H
#define JOBCONTROLLER_H

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

/**
 * @brief Manages subprocess execution for CLI commands
 *
 * Handles launching and monitoring fibmillR CLI commands:
 * - prep: Dataset preparation
 * - train: Model training
 * - predict: Running inference
 *
 * Features:
 * - Asynchronous execution via QProcess
 * - Output capture and streaming
 * - Cancellation support
 * - Progress monitoring
 */
class JobController : public QObject
{
    Q_OBJECT

public:
    enum JobType {
        NoJob,
        PrepJob,
        TrainJob,
        PredictJob
    };

    explicit JobController(QObject *parent = nullptr);
    ~JobController();

    // Job execution
    bool startPrepJob(const QString &inputDir,
                      const QString &outputDir,
                      int tileSize,
                      double overlap,
                      double valSplit,
                      const QString &annotationType = "mask");

    bool startTrainJob(const QString &dataConfig,
                       const QString &outputDir,
                       const QString &baseModel,
                       int epochs,
                       int batchSize,
                       int imageSize,
                       const QString &device);

    bool startPredictJob(const QString &modelPath,
                         const QString &input,
                         const QString &outputDir,
                         double confThreshold,
                         double iouThreshold,
                         int tileSize,
                         double overlap,
                         const QString &device);

    void cancelJob();

    // State queries
    bool isRunning() const;
    JobType currentJobType() const { return m_jobType; }
    QString lastError() const { return m_lastError; }
    QString lastOutput() const { return m_lastOutput; }

    // Configuration
    void setPythonExecutable(const QString &path);
    void setFibmillRPath(const QString &path);

signals:
    void jobStarted(JobType type);
    void jobFinished(JobType type, int exitCode, bool success);
    void jobCancelled(JobType type);
    void outputReceived(const QString &text);
    void errorReceived(const QString &text);
    void progressUpdated(int percent, const QString &message);

private slots:
    void onProcessStarted();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void onProcessError(QProcess::ProcessError error);
    void onReadyReadStdout();
    void onReadyReadStderr();

private:
    bool startProcess(const QStringList &arguments);
    void parseOutputForProgress(const QString &line);

    QProcess *m_process;
    JobType m_jobType;
    QString m_pythonExecutable;
    QString m_fibmillRPath;
    QString m_lastError;
    QString m_lastOutput;
    bool m_wasCancelled;
};

#endif // JOBCONTROLLER_H
