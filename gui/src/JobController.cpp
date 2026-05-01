#include "JobController.h"
#include <QRegularExpression>
#include <QDebug>

JobController::JobController(QObject *parent)
    : QObject(parent)
    , m_process(nullptr)
    , m_jobType(NoJob)
    , m_pythonExecutable("python3")
    , m_fibmillRPath("fibmillR")
    , m_wasCancelled(false)
{
}

JobController::~JobController()
{
    if (m_process) {
        m_process->kill();
        m_process->waitForFinished(3000);
        delete m_process;
    }
}

bool JobController::startPrepJob(const QString &inputDir,
                                  const QString &outputDir,
                                  int tileSize,
                                  double overlap,
                                  double valSplit,
                                  const QString &annotationType)
{
    Q_UNUSED(annotationType);  // No longer used

    if (isRunning()) {
        m_lastError = "A job is already running";
        return false;
    }

    QStringList args;
    args << "prep"
         << "--input-dir" << inputDir
         << "--output-dir" << outputDir
         << "--tile-size" << QString::number(tileSize)
         << "--overlap" << QString::number(overlap)
         << "--val-split" << QString::number(valSplit)
         << "--verbose";

    m_jobType = PrepJob;
    return startProcess(args);
}

bool JobController::startTrainJob(const QString &dataConfig,
                                   const QString &outputDir,
                                   const QString &baseModel,
                                   int epochs,
                                   int batchSize,
                                   int imageSize,
                                   const QString &device)
{
    if (isRunning()) {
        m_lastError = "A job is already running";
        return false;
    }

    QStringList args;
    args << "train"
         << "--data-config" << dataConfig
         << "--output-dir" << outputDir
         << "--base-model" << baseModel
         << "--epochs" << QString::number(epochs)
         << "--batch-size" << QString::number(batchSize)
         << "--image-size" << QString::number(imageSize)
         << "--verbose";

    if (!device.isEmpty() && device != "auto") {
        args << "--device" << device;
    }

    m_jobType = TrainJob;
    return startProcess(args);
}

bool JobController::startPredictJob(const QString &modelPath,
                                     const QString &input,
                                     const QString &outputDir,
                                     double confThreshold,
                                     double iouThreshold,
                                     int tileSize,
                                     double overlap,
                                     const QString &device)
{
    if (isRunning()) {
        m_lastError = "A job is already running";
        return false;
    }

    QStringList args;
    args << "predict"
         << "--model" << modelPath
         << "--input" << input
         << "--output-dir" << outputDir
         << "--conf" << QString::number(confThreshold)
         << "--iou" << QString::number(iouThreshold)
         << "--tile-size" << QString::number(tileSize)
         << "--overlap" << QString::number(overlap)
         << "--verbose";

    if (!device.isEmpty() && device != "auto") {
        args << "--device" << device;
    }

    m_jobType = PredictJob;
    return startProcess(args);
}

void JobController::cancelJob()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_wasCancelled = true;
        m_process->terminate();

        // Force kill after timeout
        if (!m_process->waitForFinished(5000)) {
            m_process->kill();
            m_process->waitForFinished(3000);
        }

        emit jobCancelled(m_jobType);
    }
}

bool JobController::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

void JobController::setPythonExecutable(const QString &path)
{
    m_pythonExecutable = path;
}

void JobController::setFibmillRPath(const QString &path)
{
    m_fibmillRPath = path;
}

bool JobController::startProcess(const QStringList &arguments)
{
    // Clean up any existing process
    if (m_process) {
        m_process->deleteLater();
    }

    m_process = new QProcess(this);
    m_wasCancelled = false;
    m_lastError.clear();
    m_lastOutput.clear();

    // Connect signals
    connect(m_process, &QProcess::started,
            this, &JobController::onProcessStarted);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &JobController::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred,
            this, &JobController::onProcessError);
    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &JobController::onReadyReadStdout);
    connect(m_process, &QProcess::readyReadStandardError,
            this, &JobController::onReadyReadStderr);

    // Build full command
    QStringList fullArgs;
    fullArgs << "-m" << m_fibmillRPath << arguments;

    qDebug() << "Starting process:" << m_pythonExecutable << fullArgs;

    m_process->start(m_pythonExecutable, fullArgs);

    if (!m_process->waitForStarted(5000)) {
        m_lastError = m_process->errorString();
        return false;
    }

    return true;
}

void JobController::onProcessStarted()
{
    qDebug() << "Job started:" << m_jobType;
    emit jobStarted(m_jobType);
}

void JobController::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    bool success = (status == QProcess::NormalExit && exitCode == 0);

    if (!success && !m_wasCancelled) {
        m_lastError = QString("Process exited with code %1").arg(exitCode);
    }

    qDebug() << "Job finished:" << m_jobType << "exitCode:" << exitCode << "success:" << success;

    JobType finishedType = m_jobType;
    m_jobType = NoJob;

    emit jobFinished(finishedType, exitCode, success);
}

void JobController::onProcessError(QProcess::ProcessError error)
{
    QString errorStr;
    switch (error) {
        case QProcess::FailedToStart:
            errorStr = "Failed to start process";
            break;
        case QProcess::Crashed:
            errorStr = "Process crashed";
            break;
        case QProcess::Timedout:
            errorStr = "Process timed out";
            break;
        case QProcess::WriteError:
            errorStr = "Write error";
            break;
        case QProcess::ReadError:
            errorStr = "Read error";
            break;
        default:
            errorStr = "Unknown error";
    }

    m_lastError = errorStr;
    emit errorReceived(errorStr);
}

void JobController::onReadyReadStdout()
{
    QString output = QString::fromUtf8(m_process->readAllStandardOutput());
    m_lastOutput += output;

    // Parse for progress updates
    QStringList lines = output.split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        emit outputReceived(line);
        parseOutputForProgress(line);
    }
}

void JobController::onReadyReadStderr()
{
    QString output = QString::fromUtf8(m_process->readAllStandardError());
    m_lastOutput += output;

    QStringList lines = output.split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        emit errorReceived(line);
    }
}

void JobController::parseOutputForProgress(const QString &line)
{
    // Parse YOLO training progress
    // Format: "     50/100     0.123    0.456    0.789"
    static QRegularExpression epochRegex(R"(^\s*(\d+)/(\d+)\s+)");
    QRegularExpressionMatch match = epochRegex.match(line);

    if (match.hasMatch()) {
        int current = match.captured(1).toInt();
        int total = match.captured(2).toInt();
        int percent = (total > 0) ? (current * 100 / total) : 0;
        emit progressUpdated(percent, QString("Epoch %1/%2").arg(current).arg(total));
    }

    // Parse tqdm progress bars
    // Format: "Processing: 50%|█████     | 5/10"
    static QRegularExpression tqdmRegex(R"((\d+)%\|)");
    match = tqdmRegex.match(line);

    if (match.hasMatch()) {
        int percent = match.captured(1).toInt();
        emit progressUpdated(percent, "Processing...");
    }
}
