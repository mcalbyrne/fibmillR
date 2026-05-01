#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStackedWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QProgressBar>
#include <QTextEdit>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QProcess>
#include <QTimer>
#include <QCheckBox>

class ImageViewer;
class JobController;
class WizardController;

/**
 * @brief Main window for FibmillR application
 *
 * Implements a wizard-style interface for:
 * 1. Loading atlas images
 * 2. Selecting grid squares (good/bad classification)
 * 3. Preparing training dataset
 * 4. Training the model
 * 5. Reviewing training results
 * 6. Running predictions
 * 7. Reviewing predictions
 * 8. Exporting results
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    // Navigation
    void onNextStep();
    void onPrevStep();
    void onStepChanged(int step);

    // Step 1: Load Images
    void onBrowseInputDir();
    void onInputDirChanged();
    void onImageSelected(QListWidgetItem *item);

    // Step 2: Select Grid Squares
    void onGridCenterChanged();
    void onGridEdgeRadiusChanged(int radius);
    void onMillableRadiusChanged(int radius);
    void onGridRotationChanged(double degrees);
    void onGridOffsetChanged();
    void onSetCenterMode(bool enabled);
    void onSelectAllInRadius();
    void onDeselectAll();
    void onInvertSelection();
    void onSaveAnnotations();
    void onLoadAnnotations();
    void onDetectWithModel();
    void onPrevImage();
    void onNextImage();
    void onGridFinderToggled(bool enabled);
    void onApplyGridFromFinder();

    // Step 3: Prepare Dataset
    void onBrowseOutputDir();
    void onStartPrep();
    void onPrepFinished(int exitCode, QProcess::ExitStatus status);

    // Step 4: Train Model
    void onBrowseDataConfig();
    void onBrowseTrainOutput();
    void onStartTraining();
    void onTrainingFinished(int exitCode, QProcess::ExitStatus status);
    void onTrainingOutput();

    // Step 5: Training Results
    void onLoadTrainingResults();

    // Step 6: Run Predictions
    void onBrowsePredictInput();
    void onBrowsePredictOutput();
    void onBrowseModel();
    void onStartPrediction();
    void onPredictionFinished(int exitCode, QProcess::ExitStatus status);

    // Step 7: Review Predictions
    void onPredictionImageSelected(QListWidgetItem *item);
    void onTogglePredictionOverlay(bool show);

    // Step 8: Export
    void onExportResults();

    // Job control
    void onCancelJob();

private:
    void setupUI();
    void setupMenuBar();
    void setupStep1_LoadImages();
    void setupStep2_SelectSquares();
    void setupStep3_PrepareDataset();
    void setupStep4_TrainModel();
    void setupStep5_TrainingResults();
    void setupStep6_RunPredictions();
    void setupStep7_ReviewPredictions();
    void setupStep8_Export();

    void connectSignals();
    void loadSettings();
    void saveSettings();

    QString getPythonExecutable() const;
    QString getFibmillRCommand() const;

    // Helper methods for annotations
    void updateSelectionStats();
    bool loadAnnotationsFromFile(const QString &filepath);
    bool saveAnnotationsToFile(const QString &filepath);

    // UI Components
    QStackedWidget *m_stackedWidget;
    WizardController *m_wizardController;
    JobController *m_jobController;

    QPushButton *m_prevButton;
    QPushButton *m_nextButton;
    QPushButton *m_cancelButton;
    QLabel *m_stepLabel;
    QProgressBar *m_progressBar;

    // Step 1: Load Images
    QWidget *m_step1Widget;
    QLineEdit *m_inputDirEdit;
    QPushButton *m_browseInputBtn;
    QListWidget *m_imageList;
    ImageViewer *m_previewViewer;

    // Step 2: Select Grid Squares
    QWidget *m_step2Widget;
    ImageViewer *m_squareViewer;
    QLabel *m_currentImageLabel;

    // Grid settings
    QLabel *m_pixelSizeLabel;
    QSpinBox *m_gridCenterXSpinBox;
    QSpinBox *m_gridCenterYSpinBox;
    QSpinBox *m_gridEdgeRadiusSpinBox;
    QSpinBox *m_millableRadiusSpinBox;
    QDoubleSpinBox *m_gridRotationSpinBox;
    QSpinBox *m_gridOffsetXSpinBox;
    QSpinBox *m_gridOffsetYSpinBox;
    QPushButton *m_setCenterButton;

    // Selection tools
    QPushButton *m_selectSquaresButton;
    QPushButton *m_selectAllButton;
    QPushButton *m_deselectAllButton;
    QPushButton *m_invertSelectionButton;

    // Grid finder
    QPushButton *m_gridFinderButton;
    QPushButton *m_applyGridButton;

    // Selection stats
    QLabel *m_selectionStatsLabel;

    // Annotation actions
    QPushButton *m_saveAnnotationButton;
    QPushButton *m_loadAnnotationButton;
    QPushButton *m_detectWithModelButton;

    // Image navigation
    QPushButton *m_prevImageButton;
    QPushButton *m_nextImageButton;

    // Step 3: Prepare Dataset
    QWidget *m_step3Widget;
    QLineEdit *m_outputDirEdit;
    QPushButton *m_browseOutputBtn;
    QSpinBox *m_tileSizeSpinBox;
    QDoubleSpinBox *m_overlapSpinBox;
    QDoubleSpinBox *m_valSplitSpinBox;
    QPushButton *m_startPrepButton;
    QTextEdit *m_prepLogEdit;

    // Step 4: Train Model
    QWidget *m_step4Widget;
    QLineEdit *m_dataConfigEdit;
    QLineEdit *m_trainOutputEdit;
    QComboBox *m_baseModelCombo;
    QSpinBox *m_epochsSpinBox;
    QSpinBox *m_batchSizeSpinBox;
    QComboBox *m_deviceCombo;
    QPushButton *m_startTrainButton;
    QTextEdit *m_trainLogEdit;

    // Step 5: Training Results
    QWidget *m_step5Widget;
    QLabel *m_resultsImageLabel;
    QTextEdit *m_metricsEdit;

    // Step 6: Run Predictions
    QWidget *m_step6Widget;
    QLineEdit *m_predictInputEdit;
    QLineEdit *m_predictOutputEdit;
    QLineEdit *m_modelPathEdit;
    QDoubleSpinBox *m_confThreshSpinBox;
    QPushButton *m_startPredictButton;
    QTextEdit *m_predictLogEdit;

    // Step 7: Review Predictions
    QWidget *m_step7Widget;
    QListWidget *m_predictionList;
    ImageViewer *m_predictionViewer;
    QPushButton *m_toggleOverlayButton;
    QLabel *m_detectionStatsLabel;
    QCheckBox *m_showGoodOnlyCheck;
    QCheckBox *m_showMillableCircleCheck;

    // Step 8: Export
    QWidget *m_step8Widget;
    QTextEdit *m_summaryEdit;
    QPushButton *m_exportButton;
    QCheckBox *m_exportGoodOnlyCheck;
    QCheckBox *m_filterByMillableCheck;
    QComboBox *m_exportFormatCombo;

    // State
    QString m_currentInputDir;
    QString m_currentImagePath;
    QString m_currentAnnotationPath;
    QString m_trainedModelPath;
    int m_currentStep;

    // Process handling
    QProcess *m_currentProcess;

    // Constants
    static const int NUM_STEPS = 8;
    static const QStringList STEP_NAMES;
};

#endif // MAINWINDOW_H
