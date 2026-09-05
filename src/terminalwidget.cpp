#include "terminalwidget.h"
#include "qtermwidget.h"
#include <QVBoxLayout>
#include <QMenu>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QFont>
#include <QFontDatabase>
#include <QFileInfo>
#include <QUrl>
#include <QDesktopServices>

TerminalWidget::TerminalWidget(QWidget *parent)
    : QWidget(parent)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_term = new QTermWidget(1, this);

    // Use system monospace font
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPointSize(11);
    m_term->setTerminalFont(font);

    // Color scheme - try to find a dark one
    QStringList schemes = m_term->getAvailableColorSchemes();
    for (const QString &s : schemes) {
        if (s.contains("Monokai") || s.contains("Tango") || s.contains("Linux") || s.contains("Dark")) {
            m_term->setColorScheme(s);
            break;
        }
    }

    m_term->setScrollBarPosition(QTermWidget::ScrollBarRight);
    m_term->setHistorySize(10000);
    m_term->setMargin(4);

    layout->addWidget(m_term);

    // Context menu
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu menu;
        menu.setStyleSheet(
            "QMenu { background-color: #1c2128; color: #c9d1d9; border: 1px solid #30363d; }"
            "QMenu::item:selected { background-color: #264f78; }"
        );
        QAction *copyAct = menu.addAction(tr("Copy\tCtrl+Shift+C"));
        QAction *pasteAct = menu.addAction(tr("Paste\tCtrl+Shift+V"));
        menu.addSeparator();
        QAction *selectAllAct = menu.addAction(tr("Select All\tCtrl+Shift+A"));
        QAction *clearAct = menu.addAction(tr("Clear"));
        menu.addSeparator();
        QAction *openDirAct = menu.addAction(tr("Open in File Manager"));
        QAction *openTermAct = menu.addAction(tr("Open New Terminal Here"));

        QAction *selected = menu.exec(mapToGlobal(pos));
        if (!selected) return;

        if (selected == copyAct)
            m_term->copyClipboard();
        else if (selected == pasteAct)
            m_term->pasteClipboard();
        else if (selected == selectAllAct) {
            // QTermWidget doesn't have selectAll - select all text by sending Ctrl+A
            QKeyEvent keyEvent(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
            QApplication::sendEvent(m_term, &keyEvent);
        }
        else if (selected == clearAct)
            m_term->clear();
        else if (selected == openDirAct) {
            QString dir = m_term->workingDirectory();
            if (!dir.isEmpty())
                QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
        } else if (selected == openTermAct) {
            QString dir = m_term->workingDirectory();
            if (!dir.isEmpty())
                emit openPath(dir);
        }
    });

    // Zoom shortcuts
    connect(m_term, &QTermWidget::termKeyPressed, this, [this](QKeyEvent *e) {
        if (e->key() == Qt::Key_Plus && e->modifiers() == Qt::ControlModifier)
            m_term->zoomIn();
        else if (e->key() == Qt::Key_Minus && e->modifiers() == Qt::ControlModifier)
            m_term->zoomOut();
    });
}

TerminalWidget::~TerminalWidget()
{
}

void TerminalWidget::setWorkingDirectory(const QString &dir)
{
    if (QFileInfo(dir).isDir())
        m_term->setWorkingDirectory(dir);
}
