#ifndef WIZARDCONTROLLER_H
#define WIZARDCONTROLLER_H

#include <QObject>
#include <QString>
#include <QStringList>

/**
 * @brief Manages wizard navigation and step validation
 *
 * Controls the flow through the 8-step workflow:
 * 1. Load Images
 * 2. Paint Masks
 * 3. Prepare Dataset
 * 4. Train Model
 * 5. Training Results
 * 6. Run Predictions
 * 7. Review Predictions
 * 8. Export
 */
class WizardController : public QObject
{
    Q_OBJECT

public:
    explicit WizardController(QObject *parent = nullptr);
    ~WizardController();

    // Navigation
    int currentStep() const { return m_currentStep; }
    int totalSteps() const { return m_totalSteps; }

    bool canGoNext() const;
    bool canGoPrev() const;

    void goNext();
    void goPrev();
    void goToStep(int step);

    // Step information
    QString stepName(int step) const;
    QString currentStepName() const;
    bool isStepComplete(int step) const;

    // Step completion tracking
    void markStepComplete(int step, bool complete = true);
    void setStepEnabled(int step, bool enabled);
    bool isStepEnabled(int step) const;

    // Validation
    void setStepValidator(int step, std::function<bool()> validator);
    bool validateCurrentStep() const;

signals:
    void stepChanged(int step);
    void stepCompleted(int step);
    void canNavigateChanged(bool canNext, bool canPrev);
    void validationFailed(int step, const QString &message);

private:
    void updateNavigationState();

    int m_currentStep;
    int m_totalSteps;
    QStringList m_stepNames;
    QVector<bool> m_stepsComplete;
    QVector<bool> m_stepsEnabled;
    QVector<std::function<bool()>> m_validators;
};

#endif // WIZARDCONTROLLER_H
