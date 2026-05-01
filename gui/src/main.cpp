#include <QApplication>
#include <QStyleFactory>
#include <QIcon>
#include <QPalette>
#include "MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Set application metadata
    app.setApplicationName("FibmillR");
    app.setApplicationVersion("0.1.0");
    app.setOrganizationName("FibmillR");
    app.setOrganizationDomain("fibmillr.local");

    // Set application icon
    app.setWindowIcon(QIcon(":/logo.png"));

    // Monochrome Dark Theme Setup
    app.setStyle("Fusion");
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(40, 40, 40));
    darkPalette.setColor(QPalette::WindowText, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::Base, QColor(20, 20, 20));
    darkPalette.setColor(QPalette::AlternateBase, QColor(40, 40, 40));
    darkPalette.setColor(QPalette::ToolTipBase, Qt::white);
    darkPalette.setColor(QPalette::ToolTipText, Qt::white);
    darkPalette.setColor(QPalette::Text, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::Button, QColor(40, 40, 40));
    darkPalette.setColor(QPalette::ButtonText, QColor(220, 220, 220));
    darkPalette.setColor(QPalette::BrightText, Qt::white);
    darkPalette.setColor(QPalette::Link, QColor(200, 200, 200));
    darkPalette.setColor(QPalette::Highlight, QColor(100, 100, 100));
    darkPalette.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(darkPalette);

    // Create and show main window
    MainWindow mainWindow;
    mainWindow.setWindowTitle("FibmillR - Atlas Millable Region Identifier");
    mainWindow.resize(1400, 900);
    mainWindow.show();

    return app.exec();
}
