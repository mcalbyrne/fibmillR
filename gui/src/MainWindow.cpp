#include "MainWindow.h"
#include "ImageViewer.h"
#include "JobController.h"
#include "WizardController.h"
#include "Style.h"

#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QSplitter>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QPixmap>
#include <QInputDialog>
#include <QtMath>
#include <QStandardPaths>
#include <QApplication>
#include <algorithm>

const QStringList MainWindow::STEP_NAMES = {
    "Load Images",
    "Select Grid Squares",
    "Prepare Dataset",
    "Train Model",
    "Training Results",
    "Run Predictions",
    "Review Predictions",
    "Export"
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_stackedWidget(nullptr)
    , m_wizardController(nullptr)
    , m_jobController(nullptr)
    , m_currentStep(0)
    , m_currentProcess(nullptr)
{
    setupUI();
    setupMenuBar();
    connectSignals();
    loadSettings();

    // Initialize to first step
    onStepChanged(0);
}

MainWindow::~MainWindow()
{
    saveSettings();
}

void MainWindow::setupUI()
{
    // Apply monochrome dark theme
    setStyleSheet(FibmillRStyle);

    // Create central widget with main layout
    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(10, 10, 10, 10);

    // Step indicator at top
    QHBoxLayout *stepLayout = new QHBoxLayout();
    m_stepLabel = new QLabel("Step 1 of 8: Load Images");
    m_stepLabel->setStyleSheet("font-size: 16px; font-weight: bold; color: #f5f5f7;");
    stepLayout->addWidget(m_stepLabel);
    stepLayout->addStretch();

    m_progressBar = new QProgressBar();
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setFixedWidth(200);
    m_progressBar->setVisible(false);
    stepLayout->addWidget(m_progressBar);

    mainLayout->addLayout(stepLayout);

    // Stacked widget for steps
    m_stackedWidget = new QStackedWidget();
    mainLayout->addWidget(m_stackedWidget, 1);

    // Setup each step
    setupStep1_LoadImages();
    setupStep2_SelectSquares();
    setupStep3_PrepareDataset();
    setupStep4_TrainModel();
    setupStep5_TrainingResults();
    setupStep6_RunPredictions();
    setupStep7_ReviewPredictions();
    setupStep8_Export();

    // Navigation buttons at bottom
    QHBoxLayout *navLayout = new QHBoxLayout();

    m_cancelButton = new QPushButton("Cancel Job");
    m_cancelButton->setEnabled(false);
    navLayout->addWidget(m_cancelButton);

    navLayout->addStretch();

    m_prevButton = new QPushButton("< Previous");
    m_prevButton->setEnabled(false);
    navLayout->addWidget(m_prevButton);

    m_nextButton = new QPushButton("Next >");
    navLayout->addWidget(m_nextButton);

    mainLayout->addLayout(navLayout);

    // Create controllers
    m_wizardController = new WizardController(this);
    m_jobController = new JobController(this);
}

void MainWindow::setupMenuBar()
{
    QMenuBar *menuBar = this->menuBar();

    // File menu
    QMenu *fileMenu = menuBar->addMenu("&File");

    QAction *openAction = fileMenu->addAction("&Open Directory...");
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, &MainWindow::onBrowseInputDir);

    fileMenu->addSeparator();

    QAction *exitAction = fileMenu->addAction("E&xit");
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    // View menu
    QMenu *viewMenu = menuBar->addMenu("&View");

    QAction *fitAction = viewMenu->addAction("&Fit to Window");
    fitAction->setShortcut(QKeySequence(Qt::Key_F));

    QAction *resetAction = viewMenu->addAction("&Reset View");
    resetAction->setShortcut(QKeySequence(Qt::Key_0));

    // Help menu
    QMenu *helpMenu = menuBar->addMenu("&Help");

    QAction *aboutAction = helpMenu->addAction("&About FibmillR");
    connect(aboutAction, &QAction::triggered, [this]() {
        QMessageBox aboutBox(this);
        aboutBox.setWindowTitle("About FibmillR");
        aboutBox.setIconPixmap(QPixmap(":/logo.png").scaled(128, 128, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        aboutBox.setText("<h2>FibmillR v0.1.0</h2>");
        aboutBox.setInformativeText(
            "Grid Square Detection for FIB Milling Target Identification\n\n"
            "Uses YOLOv8 deep learning to detect and classify grid squares\n"
            "as good or bad milling targets on cryo-EM atlas images.");
        aboutBox.exec();
    });
}

void MainWindow::setupStep1_LoadImages()
{
    m_step1Widget = new QWidget();
    QHBoxLayout *layout = new QHBoxLayout(m_step1Widget);

    // Left panel: directory selection and file list
    QVBoxLayout *leftLayout = new QVBoxLayout();

    QGroupBox *dirGroup = new QGroupBox("Input Directory");
    QHBoxLayout *dirLayout = new QHBoxLayout(dirGroup);
    m_inputDirEdit = new QLineEdit();
    m_inputDirEdit->setPlaceholderText("Select directory containing MRC files...");
    dirLayout->addWidget(m_inputDirEdit);
    m_browseInputBtn = new QPushButton("Browse...");
    dirLayout->addWidget(m_browseInputBtn);
    leftLayout->addWidget(dirGroup);

    QGroupBox *listGroup = new QGroupBox("Atlas Images");
    QVBoxLayout *listLayout = new QVBoxLayout(listGroup);
    m_imageList = new QListWidget();
    listLayout->addWidget(m_imageList);
    leftLayout->addWidget(listGroup, 1);

    layout->addLayout(leftLayout, 1);

    // Right panel: preview
    QGroupBox *previewGroup = new QGroupBox("Preview");
    QVBoxLayout *previewLayout = new QVBoxLayout(previewGroup);
    m_previewViewer = new ImageViewer();
    m_previewViewer->setMode(ImageViewer::ViewMode);
    previewLayout->addWidget(m_previewViewer);
    layout->addWidget(previewGroup, 2);

    m_stackedWidget->addWidget(m_step1Widget);
}

void MainWindow::setupStep2_SelectSquares()
{
    m_step2Widget = new QWidget();
    QHBoxLayout *layout = new QHBoxLayout(m_step2Widget);

    // Left panel: tools and grid settings
    QVBoxLayout *toolLayout = new QVBoxLayout();

    // Image navigation
    QGroupBox *navGroup = new QGroupBox("Image Navigation");
    QVBoxLayout *navLayout = new QVBoxLayout(navGroup);

    m_currentImageLabel = new QLabel("No image selected");
    m_currentImageLabel->setWordWrap(true);
    navLayout->addWidget(m_currentImageLabel);

    QHBoxLayout *navBtnLayout = new QHBoxLayout();
    m_prevImageButton = new QPushButton("< Prev");
    m_nextImageButton = new QPushButton("Next >");
    navBtnLayout->addWidget(m_prevImageButton);
    navBtnLayout->addWidget(m_nextImageButton);
    navLayout->addLayout(navBtnLayout);

    toolLayout->addWidget(navGroup);

    // Grid center settings
    QGroupBox *gridGroup = new QGroupBox("Grid Settings");
    QVBoxLayout *gridLayout = new QVBoxLayout(gridGroup);

    // Pixel size display
    m_pixelSizeLabel = new QLabel("Pixel size: unknown");
    m_pixelSizeLabel->setStyleSheet("color: #888;");
    gridLayout->addWidget(m_pixelSizeLabel);

    QHBoxLayout *centerXLayout = new QHBoxLayout();
    centerXLayout->addWidget(new QLabel("Center X:"));
    m_gridCenterXSpinBox = new QSpinBox();
    m_gridCenterXSpinBox->setRange(0, 10000);
    m_gridCenterXSpinBox->setValue(2048);
    centerXLayout->addWidget(m_gridCenterXSpinBox);
    gridLayout->addLayout(centerXLayout);

    QHBoxLayout *centerYLayout = new QHBoxLayout();
    centerYLayout->addWidget(new QLabel("Center Y:"));
    m_gridCenterYSpinBox = new QSpinBox();
    m_gridCenterYSpinBox->setRange(0, 10000);
    m_gridCenterYSpinBox->setValue(2048);
    centerYLayout->addWidget(m_gridCenterYSpinBox);
    gridLayout->addLayout(centerYLayout);

    QHBoxLayout *gridEdgeLayout = new QHBoxLayout();
    gridEdgeLayout->addWidget(new QLabel("Grid Edge:"));
    m_gridEdgeRadiusSpinBox = new QSpinBox();
    m_gridEdgeRadiusSpinBox->setRange(100, 5000);
    m_gridEdgeRadiusSpinBox->setValue(1500);
    m_gridEdgeRadiusSpinBox->setToolTip("Outer boundary of the grid (orange circle)");
    gridEdgeLayout->addWidget(m_gridEdgeRadiusSpinBox);
    gridLayout->addLayout(gridEdgeLayout);

    QHBoxLayout *millableLayout = new QHBoxLayout();
    millableLayout->addWidget(new QLabel("Millable Radius:"));
    m_millableRadiusSpinBox = new QSpinBox();
    m_millableRadiusSpinBox->setRange(0, 3000);
    m_millableRadiusSpinBox->setValue(0);
    m_millableRadiusSpinBox->setToolTip("Millable zone radius (green circle, 0 = use grid edge)");
    millableLayout->addWidget(m_millableRadiusSpinBox);
    gridLayout->addLayout(millableLayout);

    QHBoxLayout *rotationLayout = new QHBoxLayout();
    rotationLayout->addWidget(new QLabel("Grid Rotation:"));
    m_gridRotationSpinBox = new QDoubleSpinBox();
    m_gridRotationSpinBox->setRange(-180.0, 180.0);
    m_gridRotationSpinBox->setValue(0.0);
    m_gridRotationSpinBox->setSingleStep(0.5);
    m_gridRotationSpinBox->setSuffix(" deg");
    rotationLayout->addWidget(m_gridRotationSpinBox);
    gridLayout->addLayout(rotationLayout);

    QHBoxLayout *offsetXLayout = new QHBoxLayout();
    offsetXLayout->addWidget(new QLabel("Offset X:"));
    m_gridOffsetXSpinBox = new QSpinBox();
    m_gridOffsetXSpinBox->setRange(-1000, 1000);
    m_gridOffsetXSpinBox->setValue(0);
    m_gridOffsetXSpinBox->setSingleStep(1);
    m_gridOffsetXSpinBox->setSuffix(" px");
    offsetXLayout->addWidget(m_gridOffsetXSpinBox);
    gridLayout->addLayout(offsetXLayout);

    QHBoxLayout *offsetYLayout = new QHBoxLayout();
    offsetYLayout->addWidget(new QLabel("Offset Y:"));
    m_gridOffsetYSpinBox = new QSpinBox();
    m_gridOffsetYSpinBox->setRange(-1000, 1000);
    m_gridOffsetYSpinBox->setValue(0);
    m_gridOffsetYSpinBox->setSingleStep(1);
    m_gridOffsetYSpinBox->setSuffix(" px");
    offsetYLayout->addWidget(m_gridOffsetYSpinBox);
    gridLayout->addLayout(offsetYLayout);

    m_setCenterButton = new QPushButton("Set Center (Click Image)");
    m_setCenterButton->setCheckable(true);
    gridLayout->addWidget(m_setCenterButton);

    toolLayout->addWidget(gridGroup);

    // Selection tools
    QGroupBox *selectionGroup = new QGroupBox("Selection Tools");
    QVBoxLayout *selectionLayout = new QVBoxLayout(selectionGroup);

    m_selectSquaresButton = new QPushButton("Select Mode (Click Squares)");
    m_selectSquaresButton->setCheckable(true);
    m_selectSquaresButton->setChecked(true);
    selectionLayout->addWidget(m_selectSquaresButton);

    m_selectAllButton = new QPushButton("Select All in Radius");
    selectionLayout->addWidget(m_selectAllButton);

    m_deselectAllButton = new QPushButton("Deselect All");
    selectionLayout->addWidget(m_deselectAllButton);

    m_invertSelectionButton = new QPushButton("Invert Selection");
    selectionLayout->addWidget(m_invertSelectionButton);

    toolLayout->addWidget(selectionGroup);

    // Grid Finder
    QGroupBox *gridFinderGroup = new QGroupBox("Grid Finder");
    QVBoxLayout *finderLayout = new QVBoxLayout(gridFinderGroup);

    m_gridFinderButton = new QPushButton("Enable Grid Finder");
    m_gridFinderButton->setCheckable(true);
    m_gridFinderButton->setToolTip("Position two template squares on adjacent grid cells to extrapolate the full grid");
    finderLayout->addWidget(m_gridFinderButton);

    m_applyGridButton = new QPushButton("Apply Grid");
    m_applyGridButton->setEnabled(false);
    m_applyGridButton->setToolTip("Generate grid squares from the template positions");
    finderLayout->addWidget(m_applyGridButton);

    toolLayout->addWidget(gridFinderGroup);

    // Selection stats
    QGroupBox *statsGroup = new QGroupBox("Selection Statistics");
    QVBoxLayout *statsLayout = new QVBoxLayout(statsGroup);
    m_selectionStatsLabel = new QLabel("Good: 0 | Bad: 0 | Total: 0");
    statsLayout->addWidget(m_selectionStatsLabel);
    toolLayout->addWidget(statsGroup);

    // Annotation actions
    QGroupBox *annotationGroup = new QGroupBox("Annotations");
    QVBoxLayout *annotationLayout = new QVBoxLayout(annotationGroup);

    m_saveAnnotationButton = new QPushButton("Save Annotations");
    annotationLayout->addWidget(m_saveAnnotationButton);

    m_loadAnnotationButton = new QPushButton("Load Annotations");
    annotationLayout->addWidget(m_loadAnnotationButton);

    m_detectWithModelButton = new QPushButton("Detect with Model");
    m_detectWithModelButton->setToolTip("Use a trained model to automatically detect grid squares");
    annotationLayout->addWidget(m_detectWithModelButton);

    toolLayout->addWidget(annotationGroup);

    toolLayout->addStretch();
    layout->addLayout(toolLayout);

    // Main viewer for square selection
    m_squareViewer = new ImageViewer();
    m_squareViewer->setMode(ImageViewer::SelectionMode);
    layout->addWidget(m_squareViewer, 1);

    m_stackedWidget->addWidget(m_step2Widget);
}

void MainWindow::setupStep3_PrepareDataset()
{
    m_step3Widget = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(m_step3Widget);

    // Settings
    QGroupBox *settingsGroup = new QGroupBox("Dataset Settings");
    QGridLayout *gridLayout = new QGridLayout(settingsGroup);

    gridLayout->addWidget(new QLabel("Output Directory:"), 0, 0);
    m_outputDirEdit = new QLineEdit();
    gridLayout->addWidget(m_outputDirEdit, 0, 1);
    m_browseOutputBtn = new QPushButton("Browse...");
    gridLayout->addWidget(m_browseOutputBtn, 0, 2);

    gridLayout->addWidget(new QLabel("Tile Size:"), 1, 0);
    m_tileSizeSpinBox = new QSpinBox();
    m_tileSizeSpinBox->setRange(256, 2048);
    m_tileSizeSpinBox->setValue(1024);
    m_tileSizeSpinBox->setSingleStep(128);
    gridLayout->addWidget(m_tileSizeSpinBox, 1, 1);

    gridLayout->addWidget(new QLabel("Overlap:"), 2, 0);
    m_overlapSpinBox = new QDoubleSpinBox();
    m_overlapSpinBox->setRange(0.0, 0.5);
    m_overlapSpinBox->setValue(0.2);
    m_overlapSpinBox->setSingleStep(0.05);
    gridLayout->addWidget(m_overlapSpinBox, 2, 1);

    gridLayout->addWidget(new QLabel("Validation Split:"), 3, 0);
    m_valSplitSpinBox = new QDoubleSpinBox();
    m_valSplitSpinBox->setRange(0.1, 0.5);
    m_valSplitSpinBox->setValue(0.2);
    m_valSplitSpinBox->setSingleStep(0.05);
    gridLayout->addWidget(m_valSplitSpinBox, 3, 1);

    layout->addWidget(settingsGroup);

    // Start button
    m_startPrepButton = new QPushButton("Prepare Dataset");
    m_startPrepButton->setStyleSheet("font-size: 14px; padding: 10px;");
    layout->addWidget(m_startPrepButton);

    // Log output
    QGroupBox *logGroup = new QGroupBox("Output");
    QVBoxLayout *logLayout = new QVBoxLayout(logGroup);
    m_prepLogEdit = new QTextEdit();
    m_prepLogEdit->setReadOnly(true);
    m_prepLogEdit->setFont(QFont("Courier", 10));
    logLayout->addWidget(m_prepLogEdit);
    layout->addWidget(logGroup, 1);

    m_stackedWidget->addWidget(m_step3Widget);
}

void MainWindow::setupStep4_TrainModel()
{
    m_step4Widget = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(m_step4Widget);

    // Training settings
    QGroupBox *settingsGroup = new QGroupBox("Training Settings");
    QGridLayout *gridLayout = new QGridLayout(settingsGroup);

    gridLayout->addWidget(new QLabel("Data Config:"), 0, 0);
    m_dataConfigEdit = new QLineEdit();
    gridLayout->addWidget(m_dataConfigEdit, 0, 1);
    QPushButton *browseDataBtn = new QPushButton("Browse...");
    connect(browseDataBtn, &QPushButton::clicked, this, &MainWindow::onBrowseDataConfig);
    gridLayout->addWidget(browseDataBtn, 0, 2);

    gridLayout->addWidget(new QLabel("Output Directory:"), 1, 0);
    m_trainOutputEdit = new QLineEdit();
    gridLayout->addWidget(m_trainOutputEdit, 1, 1);
    QPushButton *browseTrainBtn = new QPushButton("Browse...");
    connect(browseTrainBtn, &QPushButton::clicked, this, &MainWindow::onBrowseTrainOutput);
    gridLayout->addWidget(browseTrainBtn, 1, 2);

    gridLayout->addWidget(new QLabel("Base Model:"), 2, 0);
    m_baseModelCombo = new QComboBox();
    // Detection models (not segmentation)
    m_baseModelCombo->addItems({"yolov8n.pt", "yolov8s.pt", "yolov8m.pt", "yolov8l.pt"});
    gridLayout->addWidget(m_baseModelCombo, 2, 1);

    gridLayout->addWidget(new QLabel("Epochs:"), 3, 0);
    m_epochsSpinBox = new QSpinBox();
    m_epochsSpinBox->setRange(1, 1000);
    m_epochsSpinBox->setValue(100);
    gridLayout->addWidget(m_epochsSpinBox, 3, 1);

    gridLayout->addWidget(new QLabel("Batch Size:"), 4, 0);
    m_batchSizeSpinBox = new QSpinBox();
    m_batchSizeSpinBox->setRange(1, 64);
    m_batchSizeSpinBox->setValue(16);
    gridLayout->addWidget(m_batchSizeSpinBox, 4, 1);

    gridLayout->addWidget(new QLabel("Device:"), 5, 0);
    m_deviceCombo = new QComboBox();
    m_deviceCombo->addItems({"cpu", "cuda", "mps", "auto"});
    m_deviceCombo->setToolTip("Note: MPS (Apple Silicon) may have issues with large batches. Use CPU for stability.");
    gridLayout->addWidget(m_deviceCombo, 5, 1);

    layout->addWidget(settingsGroup);

    // Start button
    m_startTrainButton = new QPushButton("Start Training");
    m_startTrainButton->setStyleSheet("font-size: 14px; padding: 10px;");
    layout->addWidget(m_startTrainButton);

    // Log output
    QGroupBox *logGroup = new QGroupBox("Training Output");
    QVBoxLayout *logLayout = new QVBoxLayout(logGroup);
    m_trainLogEdit = new QTextEdit();
    m_trainLogEdit->setReadOnly(true);
    m_trainLogEdit->setFont(QFont("Courier", 10));
    logLayout->addWidget(m_trainLogEdit);
    layout->addWidget(logGroup, 1);

    m_stackedWidget->addWidget(m_step4Widget);
}

void MainWindow::setupStep5_TrainingResults()
{
    m_step5Widget = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(m_step5Widget);

    // Results display
    QHBoxLayout *resultsLayout = new QHBoxLayout();

    // Metrics
    QGroupBox *metricsGroup = new QGroupBox("Training Metrics");
    QVBoxLayout *metricsLayout = new QVBoxLayout(metricsGroup);
    m_metricsEdit = new QTextEdit();
    m_metricsEdit->setReadOnly(true);
    metricsLayout->addWidget(m_metricsEdit);
    resultsLayout->addWidget(metricsGroup, 1);

    // Plots
    QGroupBox *plotsGroup = new QGroupBox("Training Plots");
    QVBoxLayout *plotsLayout = new QVBoxLayout(plotsGroup);
    m_resultsImageLabel = new QLabel("Training results will appear here");
    m_resultsImageLabel->setAlignment(Qt::AlignCenter);
    m_resultsImageLabel->setMinimumSize(400, 300);
    plotsLayout->addWidget(m_resultsImageLabel);
    resultsLayout->addWidget(plotsGroup, 2);

    layout->addLayout(resultsLayout);

    m_stackedWidget->addWidget(m_step5Widget);
}

void MainWindow::setupStep6_RunPredictions()
{
    m_step6Widget = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(m_step6Widget);

    // Prediction settings
    QGroupBox *settingsGroup = new QGroupBox("Prediction Settings");
    QGridLayout *gridLayout = new QGridLayout(settingsGroup);

    gridLayout->addWidget(new QLabel("Model:"), 0, 0);
    m_modelPathEdit = new QLineEdit();
    gridLayout->addWidget(m_modelPathEdit, 0, 1);
    QPushButton *browseModelBtn = new QPushButton("Browse...");
    connect(browseModelBtn, &QPushButton::clicked, this, &MainWindow::onBrowseModel);
    gridLayout->addWidget(browseModelBtn, 0, 2);

    gridLayout->addWidget(new QLabel("Input:"), 1, 0);
    m_predictInputEdit = new QLineEdit();
    gridLayout->addWidget(m_predictInputEdit, 1, 1);
    QPushButton *browsePredInputBtn = new QPushButton("Browse...");
    connect(browsePredInputBtn, &QPushButton::clicked, this, &MainWindow::onBrowsePredictInput);
    gridLayout->addWidget(browsePredInputBtn, 1, 2);

    gridLayout->addWidget(new QLabel("Output Directory:"), 2, 0);
    m_predictOutputEdit = new QLineEdit();
    gridLayout->addWidget(m_predictOutputEdit, 2, 1);
    QPushButton *browsePredOutputBtn = new QPushButton("Browse...");
    connect(browsePredOutputBtn, &QPushButton::clicked, this, &MainWindow::onBrowsePredictOutput);
    gridLayout->addWidget(browsePredOutputBtn, 2, 2);

    gridLayout->addWidget(new QLabel("Confidence:"), 3, 0);
    m_confThreshSpinBox = new QDoubleSpinBox();
    m_confThreshSpinBox->setRange(0.0, 1.0);
    m_confThreshSpinBox->setValue(0.25);
    m_confThreshSpinBox->setSingleStep(0.05);
    gridLayout->addWidget(m_confThreshSpinBox, 3, 1);

    layout->addWidget(settingsGroup);

    // Start button
    m_startPredictButton = new QPushButton("Run Predictions");
    m_startPredictButton->setStyleSheet("font-size: 14px; padding: 10px;");
    layout->addWidget(m_startPredictButton);

    // Log output
    QGroupBox *logGroup = new QGroupBox("Output");
    QVBoxLayout *logLayout = new QVBoxLayout(logGroup);
    m_predictLogEdit = new QTextEdit();
    m_predictLogEdit->setReadOnly(true);
    m_predictLogEdit->setFont(QFont("Courier", 10));
    logLayout->addWidget(m_predictLogEdit);
    layout->addWidget(logGroup, 1);

    m_stackedWidget->addWidget(m_step6Widget);
}

void MainWindow::setupStep7_ReviewPredictions()
{
    m_step7Widget = new QWidget();
    QHBoxLayout *layout = new QHBoxLayout(m_step7Widget);

    // Left panel: file list and stats
    QVBoxLayout *leftLayout = new QVBoxLayout();

    QGroupBox *listGroup = new QGroupBox("Detections");
    QVBoxLayout *listLayout = new QVBoxLayout(listGroup);
    m_predictionList = new QListWidget();
    listLayout->addWidget(m_predictionList);
    leftLayout->addWidget(listGroup, 1);

    // Detection stats
    QGroupBox *detectionStatsGroup = new QGroupBox("Detection Statistics");
    QVBoxLayout *detectionStatsLayout = new QVBoxLayout(detectionStatsGroup);
    m_detectionStatsLabel = new QLabel("Good: 0 | Bad: 0 | Total: 0");
    detectionStatsLayout->addWidget(m_detectionStatsLabel);
    leftLayout->addWidget(detectionStatsGroup);

    // Display options
    QGroupBox *displayGroup = new QGroupBox("Display Options");
    QVBoxLayout *displayLayout = new QVBoxLayout(displayGroup);

    m_toggleOverlayButton = new QPushButton("Toggle Overlay");
    m_toggleOverlayButton->setCheckable(true);
    m_toggleOverlayButton->setChecked(true);
    displayLayout->addWidget(m_toggleOverlayButton);

    m_showGoodOnlyCheck = new QCheckBox("Show Good Squares Only");
    displayLayout->addWidget(m_showGoodOnlyCheck);

    m_showMillableCircleCheck = new QCheckBox("Show Millable Zone");
    m_showMillableCircleCheck->setChecked(true);
    displayLayout->addWidget(m_showMillableCircleCheck);

    leftLayout->addWidget(displayGroup);

    layout->addLayout(leftLayout);

    // Main viewer
    m_predictionViewer = new ImageViewer();
    m_predictionViewer->setMode(ImageViewer::OverlayMode);
    layout->addWidget(m_predictionViewer, 1);

    m_stackedWidget->addWidget(m_step7Widget);
}

void MainWindow::setupStep8_Export()
{
    m_step8Widget = new QWidget();
    QVBoxLayout *layout = new QVBoxLayout(m_step8Widget);

    // Export options
    QGroupBox *exportGroup = new QGroupBox("Export Options");
    QVBoxLayout *exportLayout = new QVBoxLayout(exportGroup);

    m_exportGoodOnlyCheck = new QCheckBox("Export Good Squares Only");
    m_exportGoodOnlyCheck->setChecked(true);
    exportLayout->addWidget(m_exportGoodOnlyCheck);

    m_filterByMillableCheck = new QCheckBox("Filter by Millable Zone");
    m_filterByMillableCheck->setChecked(true);
    exportLayout->addWidget(m_filterByMillableCheck);

    QHBoxLayout *formatLayout = new QHBoxLayout();
    formatLayout->addWidget(new QLabel("Export Format:"));
    m_exportFormatCombo = new QComboBox();
    m_exportFormatCombo->addItems({"CSV", "JSON"});
    formatLayout->addWidget(m_exportFormatCombo);
    formatLayout->addStretch();
    exportLayout->addLayout(formatLayout);

    layout->addWidget(exportGroup);

    // Summary
    QGroupBox *summaryGroup = new QGroupBox("Summary");
    QVBoxLayout *summaryLayout = new QVBoxLayout(summaryGroup);
    m_summaryEdit = new QTextEdit();
    m_summaryEdit->setReadOnly(true);
    summaryLayout->addWidget(m_summaryEdit);
    layout->addWidget(summaryGroup, 1);

    m_exportButton = new QPushButton("Export Results");
    m_exportButton->setStyleSheet("font-size: 14px; padding: 10px;");
    layout->addWidget(m_exportButton);

    m_stackedWidget->addWidget(m_step8Widget);
}

void MainWindow::connectSignals()
{
    // Navigation
    connect(m_nextButton, &QPushButton::clicked, this, &MainWindow::onNextStep);
    connect(m_prevButton, &QPushButton::clicked, this, &MainWindow::onPrevStep);
    connect(m_cancelButton, &QPushButton::clicked, this, &MainWindow::onCancelJob);

    // Step 1
    connect(m_browseInputBtn, &QPushButton::clicked, this, &MainWindow::onBrowseInputDir);
    connect(m_inputDirEdit, &QLineEdit::textChanged, this, &MainWindow::onInputDirChanged);
    connect(m_imageList, &QListWidget::itemClicked, this, &MainWindow::onImageSelected);

    // Step 2 - Grid square selection
    connect(m_gridCenterXSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::onGridCenterChanged);
    connect(m_gridCenterYSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::onGridCenterChanged);
    connect(m_gridEdgeRadiusSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::onGridEdgeRadiusChanged);
    connect(m_millableRadiusSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::onMillableRadiusChanged);
    connect(m_gridRotationSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MainWindow::onGridRotationChanged);

    // Connect ImageViewer drag signals to update spinboxes
    connect(m_squareViewer, &ImageViewer::gridCenterSet, [this](int x, int y) {
        m_gridCenterXSpinBox->blockSignals(true);
        m_gridCenterYSpinBox->blockSignals(true);
        m_gridCenterXSpinBox->setValue(x);
        m_gridCenterYSpinBox->setValue(y);
        m_gridCenterXSpinBox->blockSignals(false);
        m_gridCenterYSpinBox->blockSignals(false);
    });
    connect(m_squareViewer, &ImageViewer::gridEdgeRadiusChanged, [this](int radius) {
        m_gridEdgeRadiusSpinBox->blockSignals(true);
        m_gridEdgeRadiusSpinBox->setValue(radius);
        m_gridEdgeRadiusSpinBox->blockSignals(false);
    });
    connect(m_squareViewer, &ImageViewer::millableRadiusChanged, [this](int radius) {
        m_millableRadiusSpinBox->blockSignals(true);
        m_millableRadiusSpinBox->setValue(radius);
        m_millableRadiusSpinBox->blockSignals(false);
    });

    // Handle pixel size loaded - set default grid edge to 3mm
    connect(m_squareViewer, &ImageViewer::pixelSizeLoaded, [this](double pixelSizeAngstroms) {
        if (pixelSizeAngstroms > 0) {
            // Update pixel size label
            double pixelSizeUm = pixelSizeAngstroms / 10000.0;  // Convert to micrometers
            m_pixelSizeLabel->setText(QString("Pixel size: %1 µm (%2 Å)")
                .arg(pixelSizeUm, 0, 'f', 3)
                .arg(pixelSizeAngstroms, 0, 'f', 1));
            m_pixelSizeLabel->setStyleSheet("color: #0a0;");

            // Default grid edge = 3mm = 30,000,000 Angstroms
            int defaultGridEdge = static_cast<int>(30000000.0 / pixelSizeAngstroms);
            // Clamp to reasonable range
            defaultGridEdge = qBound(100, defaultGridEdge, 5000);

            m_gridEdgeRadiusSpinBox->blockSignals(true);
            m_gridEdgeRadiusSpinBox->setValue(defaultGridEdge);
            m_gridEdgeRadiusSpinBox->blockSignals(false);
            m_squareViewer->setGridEdgeRadius(defaultGridEdge);

            qDebug() << "Set default grid edge to 3mm =" << defaultGridEdge << "pixels"
                     << "(pixel size:" << pixelSizeAngstroms << "A)";
        } else {
            m_pixelSizeLabel->setText("Pixel size: unknown");
            m_pixelSizeLabel->setStyleSheet("color: #888;");
        }
    });

    connect(m_gridOffsetXSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::onGridOffsetChanged);
    connect(m_gridOffsetYSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::onGridOffsetChanged);
    connect(m_setCenterButton, &QPushButton::toggled, this, &MainWindow::onSetCenterMode);
    connect(m_selectAllButton, &QPushButton::clicked, this, &MainWindow::onSelectAllInRadius);
    connect(m_deselectAllButton, &QPushButton::clicked, this, &MainWindow::onDeselectAll);
    connect(m_invertSelectionButton, &QPushButton::clicked, this, &MainWindow::onInvertSelection);
    connect(m_saveAnnotationButton, &QPushButton::clicked, this, &MainWindow::onSaveAnnotations);
    connect(m_loadAnnotationButton, &QPushButton::clicked, this, &MainWindow::onLoadAnnotations);
    connect(m_detectWithModelButton, &QPushButton::clicked, this, &MainWindow::onDetectWithModel);
    connect(m_prevImageButton, &QPushButton::clicked, this, &MainWindow::onPrevImage);
    connect(m_nextImageButton, &QPushButton::clicked, this, &MainWindow::onNextImage);

    // Grid Finder
    connect(m_gridFinderButton, &QPushButton::toggled, this, &MainWindow::onGridFinderToggled);
    connect(m_applyGridButton, &QPushButton::clicked, this, &MainWindow::onApplyGridFromFinder);

    // Step 3
    connect(m_browseOutputBtn, &QPushButton::clicked, this, &MainWindow::onBrowseOutputDir);
    connect(m_startPrepButton, &QPushButton::clicked, this, &MainWindow::onStartPrep);

    // Step 4
    connect(m_startTrainButton, &QPushButton::clicked, this, &MainWindow::onStartTraining);

    // Step 6
    connect(m_startPredictButton, &QPushButton::clicked, this, &MainWindow::onStartPrediction);

    // Step 7
    connect(m_predictionList, &QListWidget::itemClicked, this, &MainWindow::onPredictionImageSelected);
    connect(m_toggleOverlayButton, &QPushButton::toggled, this, &MainWindow::onTogglePredictionOverlay);

    // Step 8
    connect(m_exportButton, &QPushButton::clicked, this, &MainWindow::onExportResults);

    // Job controller
    connect(m_jobController, &JobController::outputReceived, [this](const QString &text) {
        if (m_currentStep == 2) {
            m_prepLogEdit->append(text);
        } else if (m_currentStep == 3) {
            m_trainLogEdit->append(text);
        } else if (m_currentStep == 5) {
            m_predictLogEdit->append(text);
        }
    });

    connect(m_jobController, &JobController::progressUpdated, [this](int percent, const QString &msg) {
        m_progressBar->setValue(percent);
        m_progressBar->setFormat(msg + " %p%");
    });

    connect(m_jobController, &JobController::jobStarted, [this](JobController::JobType type) {
        m_progressBar->setVisible(true);
        m_cancelButton->setEnabled(true);
    });

    connect(m_jobController, &JobController::jobFinished,
            [this](JobController::JobType type, int exitCode, bool success) {
        m_progressBar->setVisible(false);
        m_cancelButton->setEnabled(false);

        if (type == JobController::PrepJob) {
            onPrepFinished(exitCode, success ? QProcess::NormalExit : QProcess::CrashExit);
        } else if (type == JobController::TrainJob) {
            onTrainingFinished(exitCode, success ? QProcess::NormalExit : QProcess::CrashExit);
        } else if (type == JobController::PredictJob) {
            onPredictionFinished(exitCode, success ? QProcess::NormalExit : QProcess::CrashExit);
        }
    });
}

void MainWindow::loadSettings()
{
    QSettings settings;
    m_inputDirEdit->setText(settings.value("inputDir").toString());
    m_outputDirEdit->setText(settings.value("outputDir").toString());
}

void MainWindow::saveSettings()
{
    QSettings settings;
    settings.setValue("inputDir", m_inputDirEdit->text());
    settings.setValue("outputDir", m_outputDirEdit->text());
}

QString MainWindow::getPythonExecutable() const
{
    // Try to find Python in the bundled environment first
    // App is at: dist/bin/FibmillR-GUI.app/Contents/MacOS/
    // Venv is at: dist/fibmillr_env/
    QString appDir = QCoreApplication::applicationDirPath();

    // Path from MacOS dir to dist/fibmillr_env
    QString bundledPython = appDir + "/../../../../fibmillr_env/bin/python";
    if (QFile::exists(bundledPython)) {
        return bundledPython;
    }

    // Alternative: relative to Contents
    bundledPython = appDir + "/../Resources/fibmillr_env/bin/python";
    if (QFile::exists(bundledPython)) {
        return bundledPython;
    }

    return "python3";
}

QString MainWindow::getFibmillRCommand() const
{
    return "fibmillR";
}

// Navigation slots
void MainWindow::onNextStep()
{
    if (m_currentStep < NUM_STEPS - 1) {
        m_currentStep++;
        onStepChanged(m_currentStep);
    }
}

void MainWindow::onPrevStep()
{
    if (m_currentStep > 0) {
        m_currentStep--;
        onStepChanged(m_currentStep);
    }
}

void MainWindow::onStepChanged(int step)
{
    m_currentStep = step;
    m_stackedWidget->setCurrentIndex(step);

    m_stepLabel->setText(QString("Step %1 of %2: %3")
        .arg(step + 1)
        .arg(NUM_STEPS)
        .arg(STEP_NAMES[step]));

    m_prevButton->setEnabled(step > 0);
    m_nextButton->setEnabled(step < NUM_STEPS - 1);

    // Load training results when entering step 5
    if (step == 4) {
        onLoadTrainingResults();
    }
}

// Step 1 slots
void MainWindow::onBrowseInputDir()
{
    QString dir = QFileDialog::getExistingDirectory(this, "Select Atlas Image Directory",
        m_inputDirEdit->text());
    if (!dir.isEmpty()) {
        m_inputDirEdit->setText(dir);
    }
}

void MainWindow::onInputDirChanged()
{
    m_imageList->clear();
    QString dir = m_inputDirEdit->text();

    if (dir.isEmpty() || !QDir(dir).exists()) {
        return;
    }

    m_currentInputDir = dir;
    QDir inputDir(dir);
    QStringList filters;
    filters << "*.mrc" << "*.MRC";

    QStringList files = inputDir.entryList(filters, QDir::Files, QDir::Name);
    m_imageList->addItems(files);
}

void MainWindow::onImageSelected(QListWidgetItem *item)
{
    QString filepath = m_currentInputDir + "/" + item->text();
    m_currentImagePath = filepath;

    // Load the image in preview (use MRC loader for .mrc files)
    if (filepath.toLower().endsWith(".mrc")) {
        m_previewViewer->loadMRCImage(filepath);
        m_squareViewer->loadMRCImage(filepath);
    } else {
        m_previewViewer->loadImage(filepath);
        m_squareViewer->loadImage(filepath);
    }
    m_currentImageLabel->setText(item->text());

    // Check for existing annotation JSON
    QString annotationPath = filepath;
    annotationPath.replace(".mrc", ".json", Qt::CaseInsensitive);
    annotationPath.replace(".MRC", ".json", Qt::CaseInsensitive);

    if (QFile::exists(annotationPath)) {
        loadAnnotationsFromFile(annotationPath);
        m_currentAnnotationPath = annotationPath;
    } else {
        // Create empty annotation
        m_squareViewer->clearSquares();
        m_currentAnnotationPath = annotationPath;
    }

    updateSelectionStats();
}

// Step 2 slots - Grid square selection
void MainWindow::onGridCenterChanged()
{
    int cx = m_gridCenterXSpinBox->value();
    int cy = m_gridCenterYSpinBox->value();
    m_squareViewer->setGridCenter(cx, cy);
}

void MainWindow::onGridEdgeRadiusChanged(int radius)
{
    m_squareViewer->setGridEdgeRadius(radius);
}

void MainWindow::onMillableRadiusChanged(int radius)
{
    m_squareViewer->setMillableRadius(radius);
}

void MainWindow::onGridRotationChanged(double degrees)
{
    m_squareViewer->setGridRotation(degrees);
}

void MainWindow::onGridOffsetChanged()
{
    int offsetX = m_gridOffsetXSpinBox->value();
    int offsetY = m_gridOffsetYSpinBox->value();
    m_squareViewer->setGridOffset(offsetX, offsetY);
}

void MainWindow::onSetCenterMode(bool enabled)
{
    if (enabled) {
        m_selectSquaresButton->setChecked(false);
        m_squareViewer->setInteractionMode(ImageViewer::SetCenterMode);
    } else {
        m_squareViewer->setInteractionMode(ImageViewer::SelectSquareMode);
    }
}

void MainWindow::onSelectAllInRadius()
{
    m_squareViewer->selectAllSquaresInRadius();
    updateSelectionStats();
}

void MainWindow::onDeselectAll()
{
    m_squareViewer->deselectAllSquares();
    updateSelectionStats();
}

void MainWindow::onInvertSelection()
{
    m_squareViewer->invertSelection();
    updateSelectionStats();
}

void MainWindow::onSaveAnnotations()
{
    if (m_currentAnnotationPath.isEmpty()) {
        QMessageBox::warning(this, "Error", "No image selected");
        return;
    }

    if (saveAnnotationsToFile(m_currentAnnotationPath)) {
        QMessageBox::information(this, "Success", "Annotations saved successfully");
    } else {
        QMessageBox::warning(this, "Error", "Failed to save annotations");
    }
}

void MainWindow::onLoadAnnotations()
{
    QString filepath = QFileDialog::getOpenFileName(this, "Load Annotations",
        m_currentInputDir, "JSON files (*.json)");
    if (!filepath.isEmpty()) {
        loadAnnotationsFromFile(filepath);
    }
}

void MainWindow::onDetectWithModel()
{
    if (m_currentImagePath.isEmpty()) {
        QMessageBox::warning(this, "Error", "Please load an image first");
        return;
    }

    // Ask for the model path
    QString modelPath = QFileDialog::getOpenFileName(this, "Select Trained Model",
        m_trainedModelPath.isEmpty() ? QDir::homePath() : QFileInfo(m_trainedModelPath).absolutePath(),
        "Model files (*.pt);;All files (*)");

    if (modelPath.isEmpty()) {
        return;
    }

    m_trainedModelPath = modelPath;

    // Create a temporary output directory for predictions
    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QString outputDir = tempDir + "/fibmillr_detect_" + QString::number(QCoreApplication::applicationPid());
    QDir().mkpath(outputDir);

    // Run prediction using Python
    QProcess process;
    QStringList args;
    args << "-m" << "fibmillR" << "predict"
         << "--model" << modelPath
         << "--input" << m_currentImagePath
         << "--output-dir" << outputDir
         << "--conf" << "0.25"
         << "--create-annotations"
         << "--verbose";

    QString pythonPath = getPythonExecutable();

    QApplication::setOverrideCursor(Qt::WaitCursor);
    process.start(pythonPath, args);

    if (!process.waitForFinished(120000)) {  // 2 minute timeout
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, "Error", "Detection timed out or failed to start");
        return;
    }

    QApplication::restoreOverrideCursor();

    if (process.exitCode() != 0) {
        QString errorOutput = process.readAllStandardError();
        QMessageBox::warning(this, "Detection Failed",
            QString("Detection failed with exit code %1.\n\nError: %2")
            .arg(process.exitCode())
            .arg(errorOutput.left(500)));
        return;
    }

    // Load the generated annotation file (saved next to the input image)
    QFileInfo imageInfo(m_currentImagePath);
    QString annotationPath = imageInfo.absolutePath() + "/" + imageInfo.completeBaseName() + ".json";

    if (!QFile::exists(annotationPath)) {
        QMessageBox::warning(this, "Error", "Detection completed but no annotation file was generated");
        return;
    }

    // Load the detections
    QFile file(annotationPath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "Error", "Failed to open detection results");
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    QJsonObject root = doc.object();

    // Extract squares from detections
    QJsonArray squares = root["squares"].toArray();
    QVector<QRectF> boxes;
    QVector<bool> selections;
    QVector<double> widths, heights;

    // First pass: collect all boxes and their sizes
    for (const QJsonValue &val : squares) {
        QJsonObject sq = val.toObject();
        QJsonArray bbox = sq["bbox"].toArray();

        if (bbox.size() >= 4) {
            double x1 = bbox[0].toDouble();
            double y1 = bbox[1].toDouble();
            double x2 = bbox[2].toDouble();
            double y2 = bbox[3].toDouble();

            boxes.append(QRectF(x1, y1, x2 - x1, y2 - y1));
            widths.append(x2 - x1);
            heights.append(y2 - y1);
            selections.append(sq["selected"].toBool(false));
        }
    }

    // Drop detections whose centers fall outside the millable zone.
    int rawDetections = boxes.size();
    {
        QVector<QRectF> kept;
        QVector<bool>   keptSel;
        QVector<double> keptW, keptH;
        for (int i = 0; i < boxes.size(); ++i) {
            if (m_squareViewer->isInMillableZone(boxes[i])) {
                kept.append(boxes[i]);
                keptSel.append(selections[i]);
                keptW.append(widths[i]);
                keptH.append(heights[i]);
            }
        }
        boxes      = kept;
        selections = keptSel;
        widths     = keptW;
        heights    = keptH;
    }
    int filteredOut = rawDetections - boxes.size();

    // Normalize all squares to median size
    if (!widths.isEmpty()) {
        std::sort(widths.begin(), widths.end());
        std::sort(heights.begin(), heights.end());
        double medianWidth = widths[widths.size() / 2];
        double medianHeight = heights[heights.size() / 2];
        // Use average of median width/height for square size
        double squareSize = (medianWidth + medianHeight) / 2.0;

        // Resize all boxes to uniform size, keeping centers
        for (int i = 0; i < boxes.size(); ++i) {
            QPointF center = boxes[i].center();
            boxes[i] = QRectF(center.x() - squareSize / 2,
                             center.y() - squareSize / 2,
                             squareSize, squareSize);
        }

        qDebug() << "Normalized" << boxes.size() << "squares to size" << squareSize;
    }

    // Keep user's current grid settings - don't override with detected values
    // Only update the squares, preserve center, radius, rotation, offset

    int goodCount = std::count(selections.begin(), selections.end(), true);
    int badCount  = selections.size() - goodCount;

    // Ask the user which detections to load.
    QString prompt = QString("Detected %1 grid squares inside the millable zone:\n"
                             "  Good (milling targets): %2\n"
                             "  Bad: %3\n")
                     .arg(boxes.size()).arg(goodCount).arg(badCount);
    if (filteredOut > 0) {
        prompt += QString("\n%1 detection%2 outside the millable zone %3 hidden.\n")
                  .arg(filteredOut)
                  .arg(filteredOut == 1 ? "" : "s")
                  .arg(filteredOut == 1 ? "was" : "were");
    }
    prompt += "\nWhich would you like to show?";

    QMessageBox choice(this);
    choice.setIcon(QMessageBox::Question);
    choice.setWindowTitle("Detection Complete");
    choice.setText(prompt);
    QPushButton *bothBtn = choice.addButton("Show good and bad", QMessageBox::AcceptRole);
    QPushButton *goodBtn = choice.addButton("Show only good",    QMessageBox::ActionRole);
    choice.setDefaultButton(bothBtn);
    choice.exec();

    if (choice.clickedButton() == goodBtn) {
        QVector<QRectF> kept;
        QVector<bool>   keptSel;
        for (int i = 0; i < boxes.size(); ++i) {
            if (selections[i]) {
                kept.append(boxes[i]);
                keptSel.append(true);
            }
        }
        boxes      = kept;
        selections = keptSel;
        badCount   = 0;
    }

    m_squareViewer->setSquares(boxes, selections);
    updateSelectionStats();

    // Clean up temp directory
    QDir(outputDir).removeRecursively();
}

void MainWindow::onPrevImage()
{
    if (m_imageList->count() == 0) {
        return;
    }

    // Auto-save current annotations before switching
    if (!m_currentAnnotationPath.isEmpty() && m_squareViewer->getTotalSquareCount() > 0) {
        saveAnnotationsToFile(m_currentAnnotationPath);
    }

    int currentRow = m_imageList->currentRow();
    int newRow = currentRow - 1;
    if (newRow < 0) {
        newRow = m_imageList->count() - 1;  // Wrap to last
    }

    m_imageList->setCurrentRow(newRow);
    onImageSelected(m_imageList->item(newRow));
}

void MainWindow::onNextImage()
{
    if (m_imageList->count() == 0) {
        return;
    }

    // Auto-save current annotations before switching
    if (!m_currentAnnotationPath.isEmpty() && m_squareViewer->getTotalSquareCount() > 0) {
        saveAnnotationsToFile(m_currentAnnotationPath);
    }

    int currentRow = m_imageList->currentRow();
    int newRow = currentRow + 1;
    if (newRow >= m_imageList->count()) {
        newRow = 0;  // Wrap to first
    }

    m_imageList->setCurrentRow(newRow);
    onImageSelected(m_imageList->item(newRow));
}

void MainWindow::onGridFinderToggled(bool enabled)
{
    m_squareViewer->setGridFinderActive(enabled);
    m_applyGridButton->setEnabled(enabled);

    // Disable other mode buttons when grid finder is active
    if (enabled) {
        m_selectSquaresButton->setChecked(false);
        m_setCenterButton->setChecked(false);
    }
}

void MainWindow::onApplyGridFromFinder()
{
    QVector<QRectF> squares = m_squareViewer->generateGridFromTemplates();

    if (squares.isEmpty()) {
        QMessageBox::warning(this, "Grid Finder",
            "No grid squares could be generated. Make sure the template squares "
            "are positioned correctly and the grid edge radius is set.");
        return;
    }

    // Create selections (all false by default)
    QVector<bool> selections(squares.size(), false);

    // Use template rotation for the applied squares
    // Each square rotates around its own center (like the preview shows)
    double templateRotation = m_squareViewer->getTemplateRotation();

    m_gridRotationSpinBox->blockSignals(true);
    m_gridRotationSpinBox->setValue(templateRotation);
    m_gridRotationSpinBox->blockSignals(false);
    m_squareViewer->setGridRotation(templateRotation);
    m_squareViewer->setLocalRotation(true);

    // Apply squares to viewer
    m_squareViewer->setSquares(squares, selections);

    // Disable grid finder mode
    m_squareViewer->setGridFinderActive(false);
    m_gridFinderButton->setChecked(false);
    m_applyGridButton->setEnabled(false);

    // Update stats
    updateSelectionStats();

    QMessageBox::information(this, "Grid Finder",
        QString("Generated %1 grid squares from template.").arg(squares.size()));
}

void MainWindow::updateSelectionStats()
{
    int good = m_squareViewer->getSelectedSquareCount();
    int total = m_squareViewer->getTotalSquareCount();
    int bad = total - good;

    m_selectionStatsLabel->setText(QString("Good: %1 | Bad: %2 | Total: %3")
        .arg(good).arg(bad).arg(total));
}

bool MainWindow::loadAnnotationsFromFile(const QString &filepath)
{
    QFile file(filepath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    QJsonObject root = doc.object();

    // Load grid center
    QJsonArray centerArray = root["grid_center"].toArray();
    if (centerArray.size() >= 2) {
        m_gridCenterXSpinBox->setValue(centerArray[0].toInt());
        m_gridCenterYSpinBox->setValue(centerArray[1].toInt());
    }

    // Load pixel size if available
    if (root.contains("pixel_size_angstroms")) {
        double pixelSize = root["pixel_size_angstroms"].toDouble();
        m_squareViewer->setPixelSize(pixelSize);
        if (pixelSize > 0) {
            double pixelSizeUm = pixelSize / 10000.0;
            m_pixelSizeLabel->setText(QString("Pixel size: %1 µm (%2 Å)")
                .arg(pixelSizeUm, 0, 'f', 3)
                .arg(pixelSize, 0, 'f', 1));
            m_pixelSizeLabel->setStyleSheet("color: #0a0;");
        }
    }

    // Load grid edge radius (backward compat: was called millable_radius)
    if (root.contains("grid_edge_radius")) {
        m_gridEdgeRadiusSpinBox->setValue(root["grid_edge_radius"].toInt(1500));
    } else {
        m_gridEdgeRadiusSpinBox->setValue(root["millable_radius"].toInt(1500));
    }

    // Load millable radius (backward compat: was called inner_radius)
    if (root.contains("millable_radius") && root.contains("grid_edge_radius")) {
        m_millableRadiusSpinBox->setValue(root["millable_radius"].toInt(0));
    } else {
        m_millableRadiusSpinBox->setValue(root["inner_radius"].toInt(0));
    }

    // Load grid rotation
    m_gridRotationSpinBox->setValue(root["grid_rotation"].toDouble(0.0));

    // Load local rotation mode
    bool localRotation = root["local_rotation"].toBool(false);
    m_squareViewer->setLocalRotation(localRotation);

    // Load grid offset
    QJsonArray offsetArray = root["grid_offset"].toArray();
    if (offsetArray.size() >= 2) {
        m_gridOffsetXSpinBox->setValue(offsetArray[0].toInt());
        m_gridOffsetYSpinBox->setValue(offsetArray[1].toInt());
    } else {
        m_gridOffsetXSpinBox->setValue(0);
        m_gridOffsetYSpinBox->setValue(0);
    }

    // Load squares
    QJsonArray squares = root["squares"].toArray();
    QVector<QRectF> boxes;
    QVector<bool> selections;

    for (const QJsonValue &sq : squares) {
        QJsonObject sqObj = sq.toObject();
        QJsonArray bbox = sqObj["bbox"].toArray();

        if (bbox.size() >= 4) {
            QRectF rect(bbox[0].toDouble(), bbox[1].toDouble(),
                       bbox[2].toDouble() - bbox[0].toDouble(),
                       bbox[3].toDouble() - bbox[1].toDouble());
            boxes.append(rect);
            selections.append(sqObj["selected"].toBool(false));
        }
    }

    m_squareViewer->setSquares(boxes, selections);
    m_squareViewer->setGridCenter(m_gridCenterXSpinBox->value(), m_gridCenterYSpinBox->value());
    m_squareViewer->setGridEdgeRadius(m_gridEdgeRadiusSpinBox->value());
    m_squareViewer->setMillableRadius(m_millableRadiusSpinBox->value());
    m_squareViewer->setGridRotation(m_gridRotationSpinBox->value());
    m_squareViewer->setGridOffset(m_gridOffsetXSpinBox->value(), m_gridOffsetYSpinBox->value());
    m_squareViewer->setLocalRotation(root["local_rotation"].toBool(false));

    updateSelectionStats();
    return true;
}

bool MainWindow::saveAnnotationsToFile(const QString &filepath)
{
    QJsonObject root;

    // Image info
    root["image_name"] = QFileInfo(m_currentImagePath).fileName();
    root["image_width"] = m_squareViewer->getImageWidth();
    root["image_height"] = m_squareViewer->getImageHeight();
    if (m_squareViewer->getPixelSize() > 0) {
        root["pixel_size_angstroms"] = m_squareViewer->getPixelSize();
    }

    // Grid settings
    QJsonArray centerArray;
    centerArray.append(m_gridCenterXSpinBox->value());
    centerArray.append(m_gridCenterYSpinBox->value());
    root["grid_center"] = centerArray;
    root["grid_edge_radius"] = m_gridEdgeRadiusSpinBox->value();
    root["millable_radius"] = m_millableRadiusSpinBox->value();
    root["grid_rotation"] = m_gridRotationSpinBox->value();
    root["local_rotation"] = m_squareViewer->isLocalRotation();

    QJsonArray offsetArray;
    offsetArray.append(m_gridOffsetXSpinBox->value());
    offsetArray.append(m_gridOffsetYSpinBox->value());
    root["grid_offset"] = offsetArray;

    // Squares - save raw coordinates (rotation/offset stored separately)
    QJsonArray squaresArray;
    QVector<QRectF> boxes = m_squareViewer->getSquares();
    QVector<bool> selections = m_squareViewer->getSelections();

    for (int i = 0; i < boxes.size(); ++i) {
        QJsonObject sq;
        sq["id"] = i + 1;

        QRectF box = boxes[i];

        // Save raw box coordinates - rotation/offset are stored separately
        // and will be reapplied during rendering
        QJsonArray bbox;
        bbox.append(box.left());
        bbox.append(box.top());
        bbox.append(box.right());
        bbox.append(box.bottom());
        sq["bbox"] = bbox;

        sq["selected"] = selections[i];
        sq["class"] = selections[i] ? "good_square" : "bad_square";

        QJsonArray center;
        center.append(box.center().x());
        center.append(box.center().y());
        sq["center"] = center;

        squaresArray.append(sq);
    }
    root["squares"] = squaresArray;

    QFile file(filepath);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

// Step 3 slots
void MainWindow::onBrowseOutputDir()
{
    QString dir = QFileDialog::getExistingDirectory(this, "Select Output Directory",
        m_outputDirEdit->text());
    if (!dir.isEmpty()) {
        m_outputDirEdit->setText(dir);
    }
}

void MainWindow::onStartPrep()
{
    if (m_currentInputDir.isEmpty()) {
        QMessageBox::warning(this, "Error", "Please select an input directory first");
        return;
    }

    if (m_outputDirEdit->text().isEmpty()) {
        QMessageBox::warning(this, "Error", "Please select an output directory");
        return;
    }

    m_prepLogEdit->clear();
    m_startPrepButton->setEnabled(false);

    m_jobController->setPythonExecutable(getPythonExecutable());
    m_jobController->startPrepJob(
        m_currentInputDir,
        m_outputDirEdit->text(),
        m_tileSizeSpinBox->value(),
        m_overlapSpinBox->value(),
        m_valSplitSpinBox->value()
    );
}

void MainWindow::onPrepFinished(int exitCode, QProcess::ExitStatus status)
{
    m_startPrepButton->setEnabled(true);

    if (status == QProcess::NormalExit && exitCode == 0) {
        m_prepLogEdit->append("\n=== Dataset preparation complete ===");

        // Set data config path for next step
        QString dataYaml = m_outputDirEdit->text() + "/data.yaml";
        m_dataConfigEdit->setText(dataYaml);
    } else {
        m_prepLogEdit->append("\n=== Dataset preparation failed ===");
    }
}

// Step 4 slots
void MainWindow::onBrowseDataConfig()
{
    QString filepath = QFileDialog::getOpenFileName(this, "Select Data Config",
        m_outputDirEdit->text(), "YAML files (*.yaml *.yml)");
    if (!filepath.isEmpty()) {
        m_dataConfigEdit->setText(filepath);
    }
}

void MainWindow::onBrowseTrainOutput()
{
    QString dir = QFileDialog::getExistingDirectory(this, "Select Training Output Directory",
        m_trainOutputEdit->text());
    if (!dir.isEmpty()) {
        m_trainOutputEdit->setText(dir);
    }
}

void MainWindow::onStartTraining()
{
    if (m_dataConfigEdit->text().isEmpty()) {
        QMessageBox::warning(this, "Error", "Please select a data config file");
        return;
    }

    if (m_trainOutputEdit->text().isEmpty()) {
        QMessageBox::warning(this, "Error", "Please select an output directory");
        return;
    }

    m_trainLogEdit->clear();
    m_startTrainButton->setEnabled(false);

    m_jobController->setPythonExecutable(getPythonExecutable());
    m_jobController->startTrainJob(
        m_dataConfigEdit->text(),
        m_trainOutputEdit->text(),
        m_baseModelCombo->currentText(),
        m_epochsSpinBox->value(),
        m_batchSizeSpinBox->value(),
        1024,
        m_deviceCombo->currentText()
    );
}

void MainWindow::onTrainingFinished(int exitCode, QProcess::ExitStatus status)
{
    m_startTrainButton->setEnabled(true);

    if (status == QProcess::NormalExit && exitCode == 0) {
        m_trainLogEdit->append("\n=== Training complete ===");

        // Set model path for prediction step
        QString modelPath = m_trainOutputEdit->text() + "/train/weights/best.pt";
        m_modelPathEdit->setText(modelPath);
        m_trainedModelPath = modelPath;
    } else {
        m_trainLogEdit->append("\n=== Training failed ===");
    }
}

void MainWindow::onTrainingOutput()
{
    // Handled by job controller signal
}

// Step 5 slots
void MainWindow::onLoadTrainingResults()
{
    QString trainDir = m_trainOutputEdit->text() + "/train";

    // Load metrics from results.csv if it exists
    QString resultsPath = trainDir + "/results.csv";
    QFile resultsFile(resultsPath);
    if (resultsFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QString content = resultsFile.readAll();
        m_metricsEdit->setPlainText(content);
        resultsFile.close();
    } else {
        m_metricsEdit->setPlainText("No training results found");
    }

    // Try to load results image
    QString imagePath = trainDir + "/results.png";
    if (QFile::exists(imagePath)) {
        QPixmap pixmap(imagePath);
        m_resultsImageLabel->setPixmap(pixmap.scaled(
            m_resultsImageLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}

// Step 6 slots
void MainWindow::onBrowsePredictInput()
{
    QString path = QFileDialog::getExistingDirectory(this, "Select Input Directory");
    if (!path.isEmpty()) {
        m_predictInputEdit->setText(path);
    }
}

void MainWindow::onBrowsePredictOutput()
{
    QString dir = QFileDialog::getExistingDirectory(this, "Select Output Directory");
    if (!dir.isEmpty()) {
        m_predictOutputEdit->setText(dir);
    }
}

void MainWindow::onBrowseModel()
{
    QString filepath = QFileDialog::getOpenFileName(this, "Select Model",
        m_trainOutputEdit->text(), "Model files (*.pt)");
    if (!filepath.isEmpty()) {
        m_modelPathEdit->setText(filepath);
    }
}

void MainWindow::onStartPrediction()
{
    if (m_modelPathEdit->text().isEmpty()) {
        QMessageBox::warning(this, "Error", "Please select a model");
        return;
    }

    if (m_predictInputEdit->text().isEmpty()) {
        QMessageBox::warning(this, "Error", "Please select input images");
        return;
    }

    if (m_predictOutputEdit->text().isEmpty()) {
        QMessageBox::warning(this, "Error", "Please select an output directory");
        return;
    }

    m_predictLogEdit->clear();
    m_startPredictButton->setEnabled(false);

    m_jobController->setPythonExecutable(getPythonExecutable());
    m_jobController->startPredictJob(
        m_modelPathEdit->text(),
        m_predictInputEdit->text(),
        m_predictOutputEdit->text(),
        m_confThreshSpinBox->value(),
        0.45,
        1024,
        0.2,
        m_deviceCombo->currentText()
    );
}

void MainWindow::onPredictionFinished(int exitCode, QProcess::ExitStatus status)
{
    m_startPredictButton->setEnabled(true);

    if (status == QProcess::NormalExit && exitCode == 0) {
        m_predictLogEdit->append("\n=== Prediction complete ===");

        // Load detection files into review list
        m_predictionList->clear();
        QDir outputDir(m_predictOutputEdit->text());
        QStringList filters;
        filters << "*_detections.json";
        QStringList files = outputDir.entryList(filters, QDir::Files);
        m_predictionList->addItems(files);
    } else {
        m_predictLogEdit->append("\n=== Prediction failed ===");
    }
}

// Step 7 slots
void MainWindow::onPredictionImageSelected(QListWidgetItem *item)
{
    QString detFile = m_predictOutputEdit->text() + "/" + item->text();

    // Load detection JSON
    QFile file(detFile);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    QJsonObject root = doc.object();
    QJsonArray detections = root["detections"].toArray();

    QVector<QRectF> boxes;
    QVector<int> classIds;
    QVector<float> confidences;

    int goodCount = 0, badCount = 0;

    for (const QJsonValue &det : detections) {
        QJsonObject detObj = det.toObject();
        QJsonArray bbox = detObj["bbox"].toArray();

        if (bbox.size() >= 4) {
            QRectF rect(bbox[0].toDouble(), bbox[1].toDouble(),
                       bbox[2].toDouble() - bbox[0].toDouble(),
                       bbox[3].toDouble() - bbox[1].toDouble());
            boxes.append(rect);
            classIds.append(detObj["class_id"].toInt());
            confidences.append(detObj["confidence"].toDouble());

            if (detObj["class_id"].toInt() == 0) {
                goodCount++;
            } else {
                badCount++;
            }
        }
    }

    // Update stats
    m_detectionStatsLabel->setText(QString("Good: %1 | Bad: %2 | Total: %3")
        .arg(goodCount).arg(badCount).arg(boxes.size()));

    // Load corresponding image
    QString imageName = item->text().replace("_detections.json", ".mrc");
    QString imagePath = m_predictInputEdit->text() + "/" + imageName;
    if (imagePath.toLower().endsWith(".mrc")) {
        m_predictionViewer->loadMRCImage(imagePath);
    } else {
        m_predictionViewer->loadImage(imagePath);
    }
    m_predictionViewer->setOverlayBoxes(boxes, classIds, confidences);
}

void MainWindow::onTogglePredictionOverlay(bool show)
{
    m_predictionViewer->setShowOverlay(show);
}

// Step 8 slots
void MainWindow::onExportResults()
{
    QString exportPath = QFileDialog::getSaveFileName(this, "Export Results",
        m_predictOutputEdit->text(),
        m_exportFormatCombo->currentText() == "CSV" ? "CSV files (*.csv)" : "JSON files (*.json)");

    if (exportPath.isEmpty()) {
        return;
    }

    // Gather all detections from prediction output
    QDir predDir(m_predictOutputEdit->text());
    QStringList files = predDir.entryList(QStringList() << "*_detections.json", QDir::Files);

    int totalExported = 0;
    QString format = m_exportFormatCombo->currentText().toLower();

    // For now, just copy/convert the files
    m_summaryEdit->append(QString("Exporting %1 detection files...").arg(files.count()));

    // Use the CLI export command
    m_jobController->setPythonExecutable(getPythonExecutable());

    for (const QString &file : files) {
        QString inputPath = predDir.filePath(file);
        QString outputPath = exportPath;

        if (files.count() > 1) {
            // Multiple files - append to summary
            outputPath = QFileInfo(exportPath).absolutePath() + "/" +
                        QFileInfo(file).baseName() + "." + format;
        }

        // Simple file copy for now - full export would call CLI
        QFile::copy(inputPath, outputPath);
        totalExported++;
    }

    m_summaryEdit->append(QString("Exported %1 files to %2")
        .arg(totalExported).arg(QFileInfo(exportPath).absolutePath()));

    QMessageBox::information(this, "Export Complete",
        QString("Exported %1 detection files").arg(totalExported));
}

void MainWindow::onCancelJob()
{
    m_jobController->cancelJob();
}
