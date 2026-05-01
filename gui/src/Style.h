#ifndef STYLE_H
#define STYLE_H

#include <QString>

inline const QString FibmillRStyle = R"(
    /* Base - clean dark background */
    QMainWindow {
        background-color: #1e1e1e;
    }

    QWidget {
        background-color: #1e1e1e;
        color: #f5f5f7;
        font-family: -apple-system, SF Pro Text;
    }

    /* Tooltips - light background with black text */
    QToolTip {
        background-color: #f5f5f7;
        color: #000000;
        border: 1px solid rgba(0, 0, 0, 0.2);
        border-radius: 4px;
        padding: 4px 8px;
        font-family: -apple-system, SF Pro Text;
    }

    /* Dock widgets - minimal, clean */
    QDockWidget {
        background-color: #1e1e1e;
        border: none;
    }

    QDockWidget::title {
        background-color: rgba(255, 255, 255, 0.05);
        color: #f5f5f7;
        padding: 8px;
        border-radius: 6px;
        margin: 4px;
    }

    /* Buttons - rounded, clean Apple style */
    QPushButton {
        background-color: rgba(255, 255, 255, 0.08);
        color: #f5f5f7;
        border: none;
        border-radius: 6px;
        padding: 6px 16px;
        font-weight: 500;
    }

    QPushButton:hover {
        background-color: rgba(255, 255, 255, 0.12);
    }

    QPushButton:pressed {
        background-color: rgba(255, 255, 255, 0.05);
    }

    QPushButton:disabled {
        color: rgba(245, 245, 247, 0.3);
        background-color: rgba(255, 255, 255, 0.03);
    }

    /* Input fields - clean, minimal borders */
    QLineEdit, QTextEdit, QPlainTextEdit {
        background-color: rgba(255, 255, 255, 0.06);
        color: #f5f5f7;
        border: 1px solid rgba(255, 255, 255, 0.1);
        border-radius: 6px;
        padding: 6px;
        selection-background-color: #0a84ff;
    }

    QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus {
        border: 1px solid rgba(10, 132, 255, 0.5);
        background-color: rgba(255, 255, 255, 0.08);
    }

    /* Combo boxes - Apple style dropdowns */
    QComboBox {
        background-color: rgba(255, 255, 255, 0.06);
        color: #f5f5f7;
        border: 1px solid rgba(255, 255, 255, 0.1);
        border-radius: 6px;
        padding: 6px 10px;
    }

    QComboBox:hover {
        background-color: rgba(255, 255, 255, 0.08);
        border: 1px solid rgba(255, 255, 255, 0.15);
    }

    QComboBox::drop-down {
        border: none;
        width: 20px;
    }

    QComboBox QAbstractItemView {
        background-color: #2d2d2d;
        color: #f5f5f7;
        border: 1px solid rgba(255, 255, 255, 0.1);
        border-radius: 8px;
        padding: 4px;
        selection-background-color: #0a84ff;
    }

    /* Spin boxes */
    QSpinBox, QDoubleSpinBox {
        background-color: rgba(255, 255, 255, 0.06);
        color: #f5f5f7;
        border: 1px solid rgba(255, 255, 255, 0.1);
        border-radius: 6px;
        padding: 6px;
    }

    QSpinBox:hover, QDoubleSpinBox:hover {
        background-color: rgba(255, 255, 255, 0.08);
        border: 1px solid rgba(255, 255, 255, 0.15);
    }

    /* Sliders - modern, clean */
    QSlider {
        background: transparent;
    }

    QSlider::groove:horizontal {
        background: rgba(255, 255, 255, 0.1);
        height: 4px;
        border-radius: 2px;
    }

    QSlider::handle:horizontal {
        background: #f5f5f7;
        width: 18px;
        height: 18px;
        margin: -7px 0;
        border-radius: 9px;
    }

    QSlider::handle:horizontal:hover {
        background: #ffffff;
    }

    /* Group boxes - minimal, clean */
    QGroupBox {
        border: 1px solid rgba(255, 255, 255, 0.08);
        border-radius: 8px;
        margin-top: 12px;
        padding-top: 12px;
        font-weight: 600;
        background-color: rgba(255, 255, 255, 0.02);
    }

    QGroupBox::title {
        color: #f5f5f7;
        subcontrol-origin: margin;
        subcontrol-position: top left;
        padding: 4px 12px;
        background-color: transparent;
    }

    /* Tabs - clean, modern */
    QTabWidget::pane {
        border: 1px solid rgba(255, 255, 255, 0.08);
        border-radius: 8px;
        background-color: rgba(255, 255, 255, 0.02);
        top: -1px;
    }

    QTabBar::tab {
        background-color: transparent;
        color: rgba(245, 245, 247, 0.6);
        padding: 8px 16px;
        border: none;
        border-top-left-radius: 6px;
        border-top-right-radius: 6px;
        margin-right: 2px;
    }

    QTabBar::tab:selected {
        background-color: rgba(255, 255, 255, 0.08);
        color: #f5f5f7;
    }

    QTabBar::tab:hover:!selected {
        background-color: rgba(255, 255, 255, 0.04);
        color: rgba(245, 245, 247, 0.8);
    }

    /* Lists and trees - clean backgrounds */
    QListWidget, QTreeWidget {
        background-color: rgba(255, 255, 255, 0.03);
        color: #f5f5f7;
        border: 1px solid rgba(255, 255, 255, 0.08);
        border-radius: 8px;
        padding: 4px;
    }

    QListWidget::item, QTreeWidget::item {
        border-radius: 4px;
        padding: 4px;
    }

    QListWidget::item:selected, QTreeWidget::item:selected {
        background-color: #0a84ff;
        color: #ffffff;
    }

    QListWidget::item:hover:!selected, QTreeWidget::item:hover:!selected {
        background-color: rgba(255, 255, 255, 0.06);
    }

    /* Scrollbars - minimal, Apple style */
    QScrollBar:vertical, QScrollBar:horizontal {
        background: transparent;
        border: none;
    }

    QScrollBar:vertical {
        width: 8px;
        margin: 2px;
    }

    QScrollBar:horizontal {
        height: 8px;
        margin: 2px;
    }

    QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
        background: rgba(255, 255, 255, 0.2);
        border-radius: 4px;
        min-height: 20px;
    }

    QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover {
        background: rgba(255, 255, 255, 0.3);
    }

    QScrollBar::add-line, QScrollBar::sub-line,
    QScrollBar::add-page, QScrollBar::sub-page {
        background: none;
        border: none;
    }

    /* Scroll areas - transparent background */
    QScrollArea {
        background: transparent;
        border: none;
    }

    /* Menu bar - clean, minimal */
    QMenuBar {
        background-color: #1e1e1e;
        color: #f5f5f7;
        border-bottom: 1px solid rgba(255, 255, 255, 0.08);
        padding: 4px;
    }

    QMenuBar::item {
        background-color: transparent;
        padding: 6px 12px;
        border-radius: 4px;
    }

    QMenuBar::item:selected {
        background-color: rgba(255, 255, 255, 0.08);
    }

    /* Menus - modern, rounded */
    QMenu {
        background-color: #2d2d2d;
        color: #f5f5f7;
        border: 1px solid rgba(255, 255, 255, 0.12);
        border-radius: 8px;
        padding: 4px;
    }

    QMenu::item {
        padding: 6px 24px;
        border-radius: 4px;
    }

    QMenu::item:selected {
        background-color: #0a84ff;
    }

    /* Toolbars - clean, minimal */
    QToolBar {
        background-color: rgba(255, 255, 255, 0.03);
        border: none;
        border-bottom: 1px solid rgba(255, 255, 255, 0.08);
        spacing: 4px;
        padding: 6px;
    }

    QToolButton {
        background-color: transparent;
        color: #f5f5f7;
        border: none;
        border-radius: 6px;
        padding: 6px;
    }

    QToolButton:hover {
        background-color: rgba(255, 255, 255, 0.08);
    }

    QToolButton:pressed, QToolButton:checked {
        background-color: #0a84ff;
        color: #ffffff;
    }

    /* Status bar - clean bottom bar */
    QStatusBar {
        background-color: rgba(255, 255, 255, 0.03);
        color: rgba(245, 245, 247, 0.7);
        border-top: 1px solid rgba(255, 255, 255, 0.08);
    }

    /* Progress bar - Apple style */
    QProgressBar {
        background-color: rgba(255, 255, 255, 0.08);
        border: none;
        border-radius: 4px;
        text-align: center;
        color: #f5f5f7;
        height: 8px;
    }

    QProgressBar::chunk {
        background-color: #0a84ff;
        border-radius: 4px;
    }

    /* Checkboxes - modern rounded */
    QCheckBox {
        color: #f5f5f7;
        spacing: 6px;
        background: transparent;
    }

    QCheckBox::indicator {
        width: 18px;
        height: 18px;
        background-color: rgba(255, 255, 255, 0.06);
        border: 1.5px solid rgba(255, 255, 255, 0.2);
        border-radius: 4px;
    }

    QCheckBox::indicator:hover {
        background-color: rgba(255, 255, 255, 0.08);
        border: 1.5px solid rgba(255, 255, 255, 0.3);
    }

    QCheckBox::indicator:checked {
        background-color: #0a84ff;
        border: 1.5px solid #0a84ff;
    }

    /* Labels */
    QLabel {
        color: #f5f5f7;
        background: transparent;
    }
)";

#endif // STYLE_H
