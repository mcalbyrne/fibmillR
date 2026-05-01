#include "WizardController.h"

WizardController::WizardController(QObject *parent)
    : QObject(parent)
    , m_currentStep(0)
    , m_totalSteps(8)
{
    // Initialize step names
    m_stepNames = {
        "Load Images",
        "Paint Masks",
        "Prepare Dataset",
        "Train Model",
        "Training Results",
        "Run Predictions",
        "Review Predictions",
        "Export"
    };

    // Initialize completion tracking
    m_stepsComplete.resize(m_totalSteps, false);
    m_stepsEnabled.resize(m_totalSteps, true);
    m_validators.resize(m_totalSteps, nullptr);
}

WizardController::~WizardController()
{
}

bool WizardController::canGoNext() const
{
    if (m_currentStep >= m_totalSteps - 1) {
        return false;
    }

    // Check if next step is enabled
    if (!m_stepsEnabled[m_currentStep + 1]) {
        return false;
    }

    return true;
}

bool WizardController::canGoPrev() const
{
    return m_currentStep > 0;
}

void WizardController::goNext()
{
    if (!canGoNext()) {
        return;
    }

    // Validate current step first
    if (!validateCurrentStep()) {
        return;
    }

    m_currentStep++;
    emit stepChanged(m_currentStep);
    updateNavigationState();
}

void WizardController::goPrev()
{
    if (!canGoPrev()) {
        return;
    }

    m_currentStep--;
    emit stepChanged(m_currentStep);
    updateNavigationState();
}

void WizardController::goToStep(int step)
{
    if (step < 0 || step >= m_totalSteps) {
        return;
    }

    if (!m_stepsEnabled[step]) {
        return;
    }

    m_currentStep = step;
    emit stepChanged(m_currentStep);
    updateNavigationState();
}

QString WizardController::stepName(int step) const
{
    if (step < 0 || step >= m_totalSteps) {
        return QString();
    }
    return m_stepNames[step];
}

QString WizardController::currentStepName() const
{
    return stepName(m_currentStep);
}

bool WizardController::isStepComplete(int step) const
{
    if (step < 0 || step >= m_totalSteps) {
        return false;
    }
    return m_stepsComplete[step];
}

void WizardController::markStepComplete(int step, bool complete)
{
    if (step < 0 || step >= m_totalSteps) {
        return;
    }

    m_stepsComplete[step] = complete;

    if (complete) {
        emit stepCompleted(step);
    }

    updateNavigationState();
}

void WizardController::setStepEnabled(int step, bool enabled)
{
    if (step < 0 || step >= m_totalSteps) {
        return;
    }

    m_stepsEnabled[step] = enabled;
    updateNavigationState();
}

bool WizardController::isStepEnabled(int step) const
{
    if (step < 0 || step >= m_totalSteps) {
        return false;
    }
    return m_stepsEnabled[step];
}

void WizardController::setStepValidator(int step, std::function<bool()> validator)
{
    if (step < 0 || step >= m_totalSteps) {
        return;
    }
    m_validators[step] = validator;
}

bool WizardController::validateCurrentStep() const
{
    if (m_validators[m_currentStep]) {
        return m_validators[m_currentStep]();
    }
    return true;
}

void WizardController::updateNavigationState()
{
    emit canNavigateChanged(canGoNext(), canGoPrev());
}
