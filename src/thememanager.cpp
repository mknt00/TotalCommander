#include "thememanager.h"

#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

ThemeManager* ThemeManager::instance()
{
    static ThemeManager inst;
    return &inst;
}

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent), m_currentTheme(WindowsLight)
{
}

void ThemeManager::setTheme(Theme theme)
{
    const bool changed = (m_currentTheme != theme);
    m_currentTheme = theme;

    // Always apply, including the default light theme on startup: widget
    // rules elsewhere assume the theme stylesheet provides the menu/item
    // highlight states.
    qApp->setStyle(QStyleFactory::create("Fusion"));
    qApp->setStyleSheet(theme == WindowsDark ? darkStyleSheet() : lightStyleSheet());

    // Theme tooltips via the palette, not the stylesheet: QTipLabel does not
    // account for stylesheet box properties when computing its size, which
    // clips the text (first tooltip fine, reused ones broken when moving
    // between widgets).
    QPalette pal = qApp->palette();
    if (theme == WindowsDark) {
        pal.setColor(QPalette::ToolTipBase, QColor(0x2d, 0x2d, 0x2d));
        pal.setColor(QPalette::ToolTipText, QColor(0xe0, 0xe0, 0xe0));
    } else {
        pal.setColor(QPalette::ToolTipBase, QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::ToolTipText, QColor(0x1a, 0x1a, 0x1a));
    }
    qApp->setPalette(pal);

    saveSettings();
    if (changed) emit themeChanged(theme);
}

void ThemeManager::loadSettings()
{
    QSettings settings("TotalCommander", "TotalCommander");
    int t = settings.value("theme", 0).toInt();
    setTheme(static_cast<Theme>(t));
}

void ThemeManager::saveSettings()
{
    QSettings settings("TotalCommander", "TotalCommander");
    settings.setValue("theme", static_cast<int>(m_currentTheme));
}

QString ThemeManager::lightStyleSheet() const
{
    return QString(R"(
        /* ========== Global ========== */
        QWidget {
            font-family: "Segoe UI", "Microsoft YaHei", sans-serif;
            font-size: 9pt;
            color: #1a1a1a;
        }
        QMainWindow { background: #f3f3f3; }
        QDialog { background: #f3f3f3; }

        /* ========== Menu ========== */
        QMenuBar {
            background: #f3f3f3;
            border-bottom: 1px solid #e5e5e5;
            padding: 2px 4px;
        }
        QMenuBar::item {
            background: transparent;
            padding: 4px 10px;
            border-radius: 3px;
        }
        QMenuBar::item:selected { background: #cce8ff; }
        QMenuBar::item:pressed { background: #99d1ff; }

        QMenu {
            background: #ffffff;
            border: 1px solid #cccccc;
            padding: 2px;
        }
        QMenu::item {
            padding: 6px 28px 6px 24px;
            border-radius: 2px;
        }
        QMenu::item:selected { background: #cce8ff; color: #1a1a1a; }
        QMenu::separator { height: 1px; background: #e5e5e5; margin: 4px 8px; }
        QMenu::indicator { width: 16px; height: 16px; left: 6px; }

        /* ========== Toolbar ========== */
        QToolBar {
            background: #f3f3f3;
            border-bottom: 1px solid #e5e5e5;
            padding: 2px;
            spacing: 2px;
        }
        QToolButton {
            background: transparent;
            border: 1px solid transparent;
            border-radius: 3px;
            padding: 4px;
        }
        QToolButton:hover { background: #e5f3ff; border-color: #cce8ff; }
        QToolButton:pressed { background: #cce8ff; border-color: #99d1ff; }

        /* ========== Tree View (File List) ========== */
        QTreeView {
            background: #ffffff;
            border: 1px solid #e5e5e5;
            alternate-background-color: #f9f9f9;
            selection-background-color: #cce8ff;
            outline: none;
        }
        QTreeView::item {
            padding: 3px 2px;
            border-radius: 2px;
        }
        QTreeView::item:hover { background: #e5f3ff; }
        QTreeView::item:selected { background: #cce8ff; color: #1a1a1a; }
        QTreeView::item:selected:active { background: #99d1ff; }

        /* ========== Header View ========== */
        QHeaderView::section {
            background: #f9f9f9;
            color: #1a1a1a;
            padding: 5px 8px;
            border: none;
            border-bottom: 1px solid #e5e5e5;
            border-right: 1px solid #e5e5e5;
            font-weight: 500;
        }
        QHeaderView::section:hover { background: #e5f3ff; }
        QHeaderView::section:pressed { background: #cce8ff; }

        /* ========== Line Edit (Path Bar) ========== */
        QLineEdit {
            background: #ffffff;
            border: 1px solid #d0d0d0;
            border-radius: 3px;
            padding: 4px 8px;
            selection-background-color: #0078d7;
            selection-color: #ffffff;
        }
        QLineEdit:focus { border-color: #0078d7; }

        /* ========== Status Bar ========== */
        QStatusBar {
            background: #f3f3f3;
            border-top: 1px solid #e5e5e5;
            font-size: 8pt;
            color: #666666;
        }

        /* ========== Buttons ========== */
        QPushButton {
            background: #ffffff;
            border: 1px solid #d0d0d0;
            border-radius: 3px;
            padding: 5px 16px;
            min-width: 70px;
        }
        QPushButton:hover { background: #e5f3ff; border-color: #0078d7; }
        QPushButton:pressed { background: #cce8ff; border-color: #0078d7; }
        QPushButton:default {
            background: #0078d7;
            color: #ffffff;
            border-color: #0078d7;
        }
        QPushButton:default:hover { background: #106ebe; }

        /* ========== Checkboxes ========== */
        QCheckBox { spacing: 6px; }
        QCheckBox::indicator {
            width: 16px; height: 16px;
            border: 1px solid #7a7a7a;
            border-radius: 2px;
            background: #ffffff;
        }
        QCheckBox::indicator:hover { border-color: #0078d7; }
        QCheckBox::indicator:checked {
            background: #0078d7;
            border-color: #0078d7;
            image: none;
        }

        /* ========== Combo Box ========== */
        QComboBox {
            background: #ffffff;
            border: 1px solid #d0d0d0;
            border-radius: 3px;
            padding: 4px 8px;
        }
        QComboBox:hover { border-color: #0078d7; }
        QComboBox::drop-down { border: none; width: 24px; }
        QComboBox QAbstractItemView {
            background: #ffffff;
            border: 1px solid #d0d0d0;
            selection-background-color: #cce8ff;
        }

        /* ========== Scroll Bars ========== */
        QScrollBar:vertical {
            background: #f3f3f3;
            width: 12px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #c1c1c1;
            border-radius: 6px;
            min-height: 30px;
            margin: 2px;
        }
        QScrollBar::handle:vertical:hover { background: #a8a8a8; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar:horizontal {
            background: #f3f3f3;
            height: 12px;
            margin: 0;
        }
        QScrollBar::handle:horizontal {
            background: #c1c1c1;
            border-radius: 6px;
            min-width: 30px;
            margin: 2px;
        }
        QScrollBar::handle:horizontal:hover { background: #a8a8a8; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

        /* ========== Splitter ========== */
        QSplitter::handle {
            background: #e5e5e5;
        }
        QSplitter::handle:horizontal { width: 20px; }
        QSplitter::handle:vertical { height: 4px; }

        /* ========== Table Widget ========== */
        QTableWidget, QTableView {
            background: #ffffff;
            border: 1px solid #e5e5e5;
            gridline-color: #e5e5e5;
            selection-background-color: #cce8ff;
        }
        QTableWidget::item:selected, QTableView::item:selected {
            background: #cce8ff;
            color: #1a1a1a;
        }

        /* ========== Text Edit ========== */
        QTextEdit, QPlainTextEdit {
            background: #ffffff;
            border: 1px solid #e5e5e5;
            selection-background-color: #0078d7;
            selection-color: #ffffff;
        }

        /* ========== Group Box ========== */
        QGroupBox {
            border: 1px solid #e5e5e5;
            border-radius: 4px;
            margin-top: 8px;
            padding-top: 16px;
        }
        QGroupBox::title {
            color: #666666;
            padding: 0 4px;
            left: 8px;
        }

        /* ========== Tab Widget ========== */
        QTabWidget::pane {
            border: 1px solid #e5e5e5;
            background: #ffffff;
        }
        QTabBar::tab {
            background: #f3f3f3;
            border: 1px solid #e5e5e5;
            padding: 6px 16px;
            margin-right: 2px;
            border-top-left-radius: 3px;
            border-top-right-radius: 3px;
        }
        QTabBar::tab:selected {
            background: #ffffff;
            border-bottom-color: #ffffff;
        }
        QTabBar::tab:hover { background: #e5f3ff; }

        /* ========== Progress Bar ========== */
        QProgressBar {
            border: 1px solid #e5e5e5;
            border-radius: 3px;
            text-align: center;
            background: #ffffff;
        }
        QProgressBar::chunk {
            background: #0078d7;
            border-radius: 2px;
        }

        /* Tooltips are themed via QPalette in setTheme() — stylesheet
           box properties on QToolTip clip the tooltip text. */

        /* ========== Message Box ========== */
        QMessageBox { background: #f3f3f3; }
        QMessageBox QLabel { color: #1a1a1a; }
    )");
}

QString ThemeManager::darkStyleSheet() const
{
    return QString(R"(
        /* ========== Global ========== */
        QWidget {
            font-family: "Segoe UI", "Microsoft YaHei", sans-serif;
            font-size: 9pt;
            color: #e0e0e0;
        }
        QMainWindow { background: #1e1e1e; }
        QDialog { background: #252526; }

        /* ========== Menu ========== */
        QMenuBar {
            background: #2d2d2d;
            border-bottom: 1px solid #3c3c3c;
            padding: 2px 4px;
        }
        QMenuBar::item {
            background: transparent;
            padding: 4px 10px;
            border-radius: 3px;
        }
        QMenuBar::item:selected { background: #3c3c3c; }
        QMenuBar::item:pressed { background: #0078d7; }

        QMenu {
            background: #2d2d2d;
            border: 1px solid #3c3c3c;
            padding: 2px;
        }
        QMenu::item {
            padding: 6px 28px 6px 24px;
            border-radius: 2px;
        }
        QMenu::item:selected { background: #0078d7; color: #ffffff; }
        QMenu::separator { height: 1px; background: #3c3c3c; margin: 4px 8px; }
        QMenu::indicator { width: 16px; height: 16px; left: 6px; }

        /* ========== Toolbar ========== */
        QToolBar {
            background: #2d2d2d;
            border-bottom: 1px solid #3c3c3c;
            padding: 2px;
            spacing: 2px;
        }
        QToolButton {
            background: transparent;
            border: 1px solid transparent;
            border-radius: 3px;
            padding: 4px;
        }
        QToolButton:hover { background: #3c3c3c; border-color: #0078d7; }
        QToolButton:pressed { background: #0078d7; border-color: #0078d7; }

        /* ========== Tree View (File List) ========== */
        QTreeView {
            background: #1e1e1e;
            border: 1px solid #3c3c3c;
            alternate-background-color: #252526;
            selection-background-color: #094771;
            outline: none;
        }
        QTreeView::item {
            padding: 3px 2px;
            border-radius: 2px;
        }
        QTreeView::item:hover { background: #2a2d2e; }
        QTreeView::item:selected { background: #094771; color: #ffffff; }
        QTreeView::item:selected:active { background: #0078d7; }

        /* ========== Header View ========== */
        QHeaderView::section {
            background: #2d2d2d;
            color: #e0e0e0;
            padding: 5px 8px;
            border: none;
            border-bottom: 1px solid #3c3c3c;
            border-right: 1px solid #3c3c3c;
            font-weight: 500;
        }
        QHeaderView::section:hover { background: #3c3c3c; }
        QHeaderView::section:pressed { background: #0078d7; }

        /* ========== Line Edit (Path Bar) ========== */
        QLineEdit {
            background: #3c3c3c;
            border: 1px solid #555555;
            border-radius: 3px;
            padding: 4px 8px;
            color: #e0e0e0;
            selection-background-color: #0078d7;
            selection-color: #ffffff;
        }
        QLineEdit:focus { border-color: #0078d7; }

        /* ========== Status Bar ========== */
        QStatusBar {
            background: #2d2d2d;
            border-top: 1px solid #3c3c3c;
            font-size: 8pt;
            color: #888888;
        }

        /* ========== Buttons ========== */
        QPushButton {
            background: #3c3c3c;
            border: 1px solid #555555;
            border-radius: 3px;
            padding: 5px 16px;
            min-width: 70px;
            color: #e0e0e0;
        }
        QPushButton:hover { background: #4a4a4a; border-color: #0078d7; }
        QPushButton:pressed { background: #0078d7; border-color: #0078d7; }
        QPushButton:default {
            background: #0078d7;
            color: #ffffff;
            border-color: #0078d7;
        }
        QPushButton:default:hover { background: #106ebe; }

        /* ========== Checkboxes ========== */
        QCheckBox { spacing: 6px; color: #e0e0e0; }
        QCheckBox::indicator {
            width: 16px; height: 16px;
            border: 1px solid #888888;
            border-radius: 2px;
            background: #3c3c3c;
        }
        QCheckBox::indicator:hover { border-color: #0078d7; }
        QCheckBox::indicator:checked {
            background: #0078d7;
            border-color: #0078d7;
        }

        /* ========== Combo Box ========== */
        QComboBox {
            background: #3c3c3c;
            border: 1px solid #555555;
            border-radius: 3px;
            padding: 4px 8px;
            color: #e0e0e0;
        }
        QComboBox:hover { border-color: #0078d7; }
        QComboBox::drop-down { border: none; width: 24px; }
        QComboBox QAbstractItemView {
            background: #2d2d2d;
            border: 1px solid #3c3c3c;
            selection-background-color: #0078d7;
        }

        /* ========== Scroll Bars ========== */
        QScrollBar:vertical {
            background: #1e1e1e;
            width: 12px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #555555;
            border-radius: 6px;
            min-height: 30px;
            margin: 2px;
        }
        QScrollBar::handle:vertical:hover { background: #777777; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar:horizontal {
            background: #1e1e1e;
            height: 12px;
            margin: 0;
        }
        QScrollBar::handle:horizontal {
            background: #555555;
            border-radius: 6px;
            min-width: 30px;
            margin: 2px;
        }
        QScrollBar::handle:horizontal:hover { background: #777777; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

        /* ========== Splitter ========== */
        QSplitter::handle { background: #3c3c3c; }
        QSplitter::handle:horizontal { width: 20px; }
        QSplitter::handle:vertical { height: 4px; }

        /* ========== Table Widget ========== */
        QTableWidget, QTableView {
            background: #1e1e1e;
            border: 1px solid #3c3c3c;
            gridline-color: #3c3c3c;
            selection-background-color: #094771;
        }
        QTableWidget::item:selected, QTableView::item:selected {
            background: #094771;
            color: #ffffff;
        }

        /* ========== Text Edit ========== */
        QTextEdit, QPlainTextEdit {
            background: #1e1e1e;
            border: 1px solid #3c3c3c;
            color: #e0e0e0;
            selection-background-color: #0078d7;
            selection-color: #ffffff;
        }

        /* ========== Group Box ========== */
        QGroupBox {
            border: 1px solid #3c3c3c;
            border-radius: 4px;
            margin-top: 8px;
            padding-top: 16px;
        }
        QGroupBox::title {
            color: #888888;
            padding: 0 4px;
            left: 8px;
        }

        /* ========== Tab Widget ========== */
        QTabWidget::pane {
            border: 1px solid #3c3c3c;
            background: #1e1e1e;
        }
        QTabBar::tab {
            background: #2d2d2d;
            border: 1px solid #3c3c3c;
            padding: 6px 16px;
            margin-right: 2px;
            border-top-left-radius: 3px;
            border-top-right-radius: 3px;
        }
        QTabBar::tab:selected {
            background: #1e1e1e;
            border-bottom-color: #1e1e1e;
        }
        QTabBar::tab:hover { background: #3c3c3c; }

        /* ========== Progress Bar ========== */
        QProgressBar {
            border: 1px solid #3c3c3c;
            border-radius: 3px;
            text-align: center;
            background: #3c3c3c;
        }
        QProgressBar::chunk {
            background: #0078d7;
            border-radius: 2px;
        }

        /* Tooltips are themed via QPalette in setTheme() — stylesheet
           box properties on QToolTip clip the tooltip text. */

        /* ========== Message Box ========== */
        QMessageBox { background: #252526; }
        QMessageBox QLabel { color: #e0e0e0; }
    )");
}
