#include "panelwidget.h"
#include "dirsizeworker.h"
#include "texteditorwindow.h"
#include "fileoperationservice.h"
#include "renamedialog.h"
#include "createdirdialog.h"
#include "extractdialog.h"
#include "progressdialog.h"
#include "inputdialog.h"
#include "fileopworker.h"
#include "archiveworker.h"
#include "archivecontent.h"
#include "archivebrowserdialog.h"
#include <QDir>
#include <QHeaderView>
#include <QApplication>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>
#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
#include <QLineEdit>
#include <QToolBar>
#include <QFileInfo>
#include <QDateTime>
#include <QIcon>
#include <QPixmap>
#include <QColor>
#include <QStyle>
#include <QPainter>
#include <QStyledItemDelegate>

bool PanelWidget::s_cutMode = false;
QStringList PanelWidget::s_clipboardPaths;
#include <QStandardPaths>
#include <QClipboard>
#include <QMimeData>
#include <QUrl>
#include <QProcess>
#include <QStyleFactory>
#include <QAbstractButton>
#include <QAbstractFileIconProvider>
#include <QProcess>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDrag>
#include <QAbstractItemView>
#include <QSortFilterProxyModel>
#include <QItemSelectionModel>
#include <QRegularExpression>
#include <QProgressDialog>
#include <QSet>
#include <QThread>
#include <QHash>
#include <QAtomicInt>
#include <QSettings>
#include <QElapsedTimer>
#include <QTextStream>

// ============================================================
// XDG Trash helpers (Linux ~/.local/share/Trash/)
// ============================================================

QString PanelWidget::trashPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/Trash/files");
}

QString PanelWidget::trashInfoPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/Trash/info");
}

bool PanelWidget::isInTrash() const
{
    QString trash = trashPath();
    QString cur = currentDirectory();
    return cur.startsWith(trash) || cur == trash;
}

// Read the original path from a .trashinfo metadata file.
// Format: [Trash Info]\nPath=/original/path\nDeletionDate=...
QString PanelWidget::originalPathFromTrashInfo(const QString &trashItemPath)
{
    QString infoFile = trashInfoPath() + "/"
                       + QFileInfo(trashItemPath).fileName() + ".trashinfo";
    QFile f(infoFile);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();

    QTextStream in(&f);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.startsWith("Path=")) {
            // XDG Trash Path field is URL-encoded (space -> %20, etc.)
            return QUrl::fromPercentEncoding(line.mid(5).toUtf8());
        }
    }
    return QString();
}

// ============================================================

PanelWidget::PanelWidget(QWidget *parent)
    : QWidget(parent)
    , m_fileOpService(new FileOperationService(this))
    , m_showHiddenFiles(false)
    , m_showDirSizes(false)
    , m_sizeThread(nullptr)
    , m_opThread(nullptr)
    , m_opWorker(nullptr)
{
    loadSizeCache();
    setupUI();
    setupConnections();
    setupContextMenu();
    setupToolBar();
    setupColumnHeaders();

    // Set initial directory to home
    QString home = QDir::homePath();
    m_fileModel->setRootPath(home);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(home)));
    m_pathEdit->setText(home);
    m_navigationBackHistory.push(home);
}

PanelWidget::~PanelWidget()
{
    saveSizeCache();

    // Safely stop any running background task before its thread is destroyed.
    // Call cancel() directly — the flag is atomic. A queued invocation would
    // never be delivered: the worker's event loop only regains control after
    // run() returns, so wait() would time out and we'd end up terminating a
    // thread mid file-write.
    if (m_opThread && m_opThread->isRunning()) {
        if (auto *fop = qobject_cast<FileOpWorker *>(m_opWorker)) {
            fop->cancel();
        } else if (auto *aw = qobject_cast<ArchiveWorker *>(m_opWorker)) {
            aw->cancel();
        }
        // Wake a pending overwrite prompt so the worker can exit its wait loop.
        if (m_opWorker)
            QMetaObject::invokeMethod(m_opWorker, "overwriteReply",
                                      Qt::DirectConnection, Q_ARG(int, 2));
        m_opThread->quit();
        if (!m_opThread->wait(3000)) {
            m_opThread->terminate(); // last resort; the panel is going away
            m_opThread->wait();
        }
    }
    if (m_sizeThread && m_sizeThread->isRunning()) {
        m_dirSizeStop.storeRelaxed(1);
        m_sizeThread->quit();
        if (!m_sizeThread->wait(3000)) {
            m_sizeThread->terminate();
            m_sizeThread->wait();
        }
    }
}

void PanelWidget::setupUI()
{
    m_fileModel = new ColoredFSModel(this);
    m_fileModel->setRootPath(QDir::rootPath());
    m_fileModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    m_fileModel->setResolveSymlinks(true);
    ColoredFSModel *cfm = static_cast<ColoredFSModel*>(m_fileModel);
    cfm->setDirSizeSource(&m_dirSizes, &m_showDirSizes);

    // Proxy model to keep directories always sorted at top
    m_proxyModel = new DirFirstProxyModel(this);
    m_proxyModel->setSourceModel(m_fileModel);
    m_proxyModel->setSortCaseSensitivity(Qt::CaseInsensitive);

    m_fileView = new DragDropTreeView(this);
    m_fileView->setModel(m_proxyModel);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(QDir::homePath())));
    m_fileView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fileView->setHeaderHidden(false);
    m_fileView->setSortingEnabled(true);
    m_fileView->setIndentation(15);
    m_fileView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_fileView->setAlternatingRowColors(true);
    m_fileView->setAnimated(true);
    m_fileView->setAllColumnsShowFocus(true);
    m_fileView->setIconSize(QSize(24, 24));

    // Custom delegate for white text on selected items
    m_fileView->setItemDelegate(new FileViewDelegate(m_fileView));

    // Column widths
    m_fileView->setColumnWidth(0, 260);
    m_fileView->setColumnWidth(1, 80);
    m_fileView->setColumnWidth(2, 70);
    m_fileView->setColumnWidth(3, 140);
    m_fileView->setColumnWidth(4, 80);

    m_fileView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_fileView->header()->setMinimumSectionSize(0);

    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setText(QDir::homePath());
    // Layout only — colors come from ThemeManager (dark-mode safe)
    m_pathEdit->setStyleSheet(
        "QLineEdit { border:1px solid; border-radius:4px; padding:4px 8px; font-size:14px; }"
    );

    m_filterEdit = new QLineEdit(this);
    m_filterEdit->setPlaceholderText(tr("Filter (Esc to clear)"));
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->setMaximumHeight(26);
    m_filterEdit->setVisible(false);

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
    m_layout->addWidget(m_pathEdit);
    m_layout->addWidget(m_fileView);
    m_layout->addWidget(m_filterEdit);
    setLayout(m_layout);
}

void PanelWidget::setupColumnHeaders()
{
    m_fileModel->setHeaderData(0, Qt::Horizontal, tr("Name"));
    m_fileModel->setHeaderData(1, Qt::Horizontal, tr("Size"));
    m_fileModel->setHeaderData(2, Qt::Horizontal, tr("Type"));
    m_fileModel->setHeaderData(3, Qt::Horizontal, tr("Date Modified"));

    QHeaderView *header = m_fileView->header();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(false);
    header->setStyleSheet(
        "QHeaderView::section {"
        "  padding:4px 8px;"
        "  border:none;"
        "  font-weight:normal; font-size:12px;"
        "}"
    );
}

bool PanelWidget::eventFilter(QObject *watched, QEvent *event)
{
    // Filter box: Esc clears and hides, Backspace on empty hides.
    if (watched == m_filterEdit && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Escape) {
            m_filterEdit->clear();
            m_filterEdit->hide();
            m_fileView->setFocus();
            return true;
        }
        if (ke->key() == Qt::Key_Backspace && m_filterEdit->text().isEmpty()) {
            m_filterEdit->hide();
            m_fileView->setFocus();
            return true;
        }
        return false;
    }
    if (watched == m_fileView && event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->matches(QKeySequence::Copy)) {
            copySelected();
            return true;
        }
        if (keyEvent->matches(QKeySequence::Cut)) {
            moveSelected();
            return true;
        }
        if (keyEvent->matches(QKeySequence::Paste)) {
            pasteClipboard();
            return true;
        }
        if (keyEvent->matches(QKeySequence::Delete)) {
            deleteSelected();
            return true;
        }
        if (keyEvent->key() == Qt::Key_F2) {
            renameSelected();
            return true;
        }
        if (keyEvent->key() == Qt::Key_F5) {
            copySelected(); // F5 = copy in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_F6) {
            moveSelected(); // F6 = move in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_F7) {
            createDirectory(); // F7 = new directory in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_F8) {
            deleteSelected(); // F8 = delete in Total Commander
            return true;
        }
        if (keyEvent->key() == Qt::Key_Backspace) {
            goToParent(); // Backspace = go to parent directory
            return true;
        }
        // Numpad +/-: select/deselect by wildcard mask (Total Commander)
        if (keyEvent->key() == Qt::Key_Plus
            && (keyEvent->modifiers() & Qt::KeypadModifier)) {
            selectByMask(true);
            return true;
        }
        if (keyEvent->key() == Qt::Key_Minus
            && (keyEvent->modifiers() & Qt::KeypadModifier)) {
            selectByMask(false);
            return true;
        }
        // Any printable character starts type-to-filter
        if (!keyEvent->text().isEmpty()
            && keyEvent->text().front().isPrint()
            && (keyEvent->modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier)) == 0) {
            m_filterEdit->setVisible(true);
            m_filterEdit->setFocus();
            m_filterEdit->setText(keyEvent->text());
            return true;
        }
        if (keyEvent->matches(QKeySequence::Refresh)) {
            refreshDirectory();
            return true;
        }
        if (keyEvent->key() == Qt::Key_Space) {
            // Toggle selection of current item
            QModelIndex idx = m_fileView->currentIndex();
            if (idx.isValid()) {
                QItemSelectionModel *sel = m_fileView->selectionModel();
                sel->select(idx, sel->isSelected(idx) ? QItemSelectionModel::Deselect
                                                      : QItemSelectionModel::Select);
            }
            return true;
        }
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            // Alt+Shift+Enter: compute and show all directory sizes
            if (keyEvent->modifiers().testFlag(Qt::AltModifier)
                    && keyEvent->modifiers().testFlag(Qt::ShiftModifier)) {
                computeDirSizes();
                return true;
            }
            QModelIndex idx = m_fileView->currentIndex();
            if (idx.isValid()) onItemDoubleClicked(idx);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void PanelWidget::setupConnections()
{
    // Install event filter to intercept keyboard events from QTreeView
    m_fileView->installEventFilter(this);

    connect(m_fileView, &QTreeView::doubleClicked, this, &PanelWidget::onItemDoubleClicked);
    connect(m_pathEdit, &QLineEdit::returnPressed, this, [=]() {
        onDirectoryChanged(m_pathEdit->text());
    });
    connect(m_fileView, &QTreeView::customContextMenuRequested, this, &PanelWidget::onContextMenuRequested);

    // Drag-and-drop
    DragDropTreeView *ddView = qobject_cast<DragDropTreeView*>(m_fileView);
    if (ddView) {
        connect(ddView, &DragDropTreeView::filesDropped, this, &PanelWidget::onFilesDropped);
    }
}

void PanelWidget::zipSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QString targetDir = currentDirectory();

    QStringList filePaths;
    for (const QModelIndex &idx : selected) {
        filePaths.append(m_fileModel->filePath(mapToSource(idx)));
    }

    QString zipFileName = QFileDialog::getSaveFileName(this, tr("Save ZIP File"), targetDir, tr("ZIP Files (*.zip)"));
    if (zipFileName.isEmpty()) return;

    if (!zipFileName.endsWith(".zip", Qt::CaseInsensitive)) {
        zipFileName += ".zip";
    }

    // Run archiving in the background; progress shows on the status bar
    startZipWorker(zipFileName, filePaths);
}

void PanelWidget::unzipSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    QString filePath = m_fileModel->filePath(mapToSource(selected.first()));
    QFileInfo fileInfo(filePath);

    // Check if it's a supported archive file
    QString ext = fileInfo.suffix().toLower();
    // Handle compound extensions like .tar.gz, .tar.bz2
    QString baseName = fileInfo.completeBaseName().toLower();
    QString compoundExt;
    if (baseName.endsWith(".tar")) {
        compoundExt = "tar." + ext;
    }

    bool isSupported = (ext == "zip" || ext == "rar" || ext == "7z"
                        || ext == "tar" || compoundExt == "tar.gz" || compoundExt == "tar.bz2");
    if (!isSupported) {
        QMessageBox::warning(this, tr("Invalid File"), tr("Selected file is not a supported archive format."));
        return;
    }

    // Ask the user where to extract and with what options
    ExtractDialog extractDlg(filePath, currentDirectory(), this);
    if (extractDlg.exec() != QDialog::Accepted)
        return;

    QString targetDir = extractDlg.destinationDir();
    bool overwrite = extractDlg.overwrite();

    // Run extraction in the background; progress shows on the status bar
    startExtractWorker(filePath, targetDir, overwrite, ext, compoundExt);
}

void PanelWidget::openTrash()
{
    QString trash = trashPath();
    QDir().mkpath(trash);               // ensure it exists
    addNavigationHistory(trash);
    m_fileModel->setRootPath(trash);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(trash)));
    m_pathEdit->setText(trash);
    emit directoryChanged(trash);
    updateNavButtonState();
}

void PanelWidget::restoreFromTrash()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    int restored = 0;
    int failed = 0;

    for (const QModelIndex &idx : selected) {
        QString trashItemPath = m_fileModel->filePath(mapToSource(idx));
        QString originalPath = originalPathFromTrashInfo(trashItemPath);

        if (originalPath.isEmpty()) {
            failed++;
            continue;
        }

        // Ensure the original parent directory exists
        QDir().mkpath(QFileInfo(originalPath).absolutePath());

        if (QFile::rename(trashItemPath, originalPath)) {
            // Remove the .trashinfo metadata file
            QString infoFile = trashInfoPath() + "/"
                               + QFileInfo(trashItemPath).fileName() + ".trashinfo";
            QFile::remove(infoFile);
            restored++;
        } else {
            failed++;
        }
    }

    refreshDirectory();

    if (failed > 0)
        QMessageBox::warning(this, tr("Restore"),
            tr("Restored %1 file(s), %2 failed.").arg(restored).arg(failed));
    else if (restored > 0)
        QMessageBox::information(this, tr("Restore"),
            tr("%1 file(s) restored to original location.").arg(restored));
}

void PanelWidget::setupContextMenu()
{
    m_contextMenu = new QMenu(this);
    m_openAction = m_contextMenu->addAction(tr("Open"));
    m_openWithAction = m_contextMenu->addAction(tr("Open With..."));
    m_openInEditorAction = m_contextMenu->addAction(tr("Open in Editor"));
    m_contextMenu->addSeparator();
    // No shortcuts on these actions: the panel's event filter (F-keys) and
    // the main window's Edit menu (Ctrl+C/X/V, Delete) already handle them —
    // duplicate assignments used to create ambiguous shortcuts.
    m_copyAction = m_contextMenu->addAction(tr("Copy"));
    m_moveAction = m_contextMenu->addAction(tr("Cut"));
    m_pasteAction = m_contextMenu->addAction(tr("Paste"));
    m_deleteAction = m_contextMenu->addAction(tr("Delete"));
    m_renameAction = m_contextMenu->addAction(tr("Rename"));
    m_contextMenu->addSeparator();
    m_zipAction = m_contextMenu->addAction(tr("Compress to ZIP"));
    m_unzipAction = m_contextMenu->addAction(tr("Extract"));
    m_restoreAction = m_contextMenu->addAction(tr("Restore to Original Location"));
    m_restoreAction->setVisible(false);           // shown only inside trash
    m_contextMenu->addSeparator();
    m_createDirAction = m_contextMenu->addAction(tr("New Directory"));
    m_createFileAction = m_contextMenu->addAction(tr("New File"));
    m_contextMenu->addSeparator();
    m_toggleHiddenAction = m_contextMenu->addAction(tr("Toggle Hidden Files"));
    m_refreshAction = m_contextMenu->addAction(tr("Refresh"));

    // Add actions to widget AND tree view so keyboard shortcuts work
    addAction(m_copyAction);
    addAction(m_moveAction);
    addAction(m_pasteAction);
    addAction(m_deleteAction);
    addAction(m_renameAction);
    m_fileView->addAction(m_copyAction);
    m_fileView->addAction(m_moveAction);
    m_fileView->addAction(m_pasteAction);
    m_fileView->addAction(m_deleteAction);
    m_fileView->addAction(m_renameAction);

    // Filter box behavior: Enter returns to the tree keeping the filter,
    // Esc clears and hides, Backspace on empty hides. Watched by eventFilter.
    m_filterEdit->installEventFilter(this);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &PanelWidget::applyFilter);
    connect(m_filterEdit, &QLineEdit::returnPressed, this, [this]() {
        m_fileView->setFocus();
    });

    connect(m_openAction, &QAction::triggered, this, &PanelWidget::openSelected);
    connect(m_openWithAction, &QAction::triggered, this, &PanelWidget::openSelectedWith);
    connect(m_openInEditorAction, &QAction::triggered, this, &PanelWidget::openInEditor);
    connect(m_copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(m_moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(m_pasteAction, &QAction::triggered, this, &PanelWidget::pasteClipboard);
    connect(m_deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(m_renameAction, &QAction::triggered, this, &PanelWidget::renameSelected);
    connect(m_zipAction, &QAction::triggered, this, &PanelWidget::zipSelected);
    connect(m_unzipAction, &QAction::triggered, this, &PanelWidget::unzipSelected);
    connect(m_restoreAction, &QAction::triggered, this, &PanelWidget::restoreFromTrash);
    connect(m_createDirAction, &QAction::triggered, this, &PanelWidget::createDirectory);
    connect(m_createFileAction, &QAction::triggered, this, &PanelWidget::createFile);
    connect(m_refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);
    connect(m_toggleHiddenAction, &QAction::triggered, this, &PanelWidget::toggleHiddenFiles);
}

void PanelWidget::setupToolBar()
{
    m_toolBar = new QToolBar(this);
    m_toolBar->setWindowTitle(tr("Panel Toolbar"));
    m_toolBar->setMovable(false);
    m_toolBar->setIconSize(QSize(26, 26));
    m_toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_toolBar->setStyleSheet(
        "QToolBar { border-bottom:1px solid; padding:1px; spacing:1px; }"
        "QToolButton { border:1px solid transparent; border-radius:3px; padding:3px; }"
    );

    m_backAction = m_toolBar->addAction(QIcon(":/icons/tool_back.svg"), QString());
    m_backAction->setToolTip(tr("Back"));
    m_backAction->setEnabled(false);

    m_forwardAction = m_toolBar->addAction(QIcon(":/icons/tool_forward.svg"), QString());
    m_forwardAction->setToolTip(tr("Forward"));
    m_forwardAction->setEnabled(false);

    m_upAction = m_toolBar->addAction(QIcon(":/icons/tool_up.svg"), QString());
    m_upAction->setToolTip(tr("Up"));

    m_toolBar->addSeparator();

    QAction *copyAction = m_toolBar->addAction(QIcon(":/icons/tool_copy.svg"), QString());
    copyAction->setToolTip(tr("Copy"));
    QAction *moveAction = m_toolBar->addAction(QIcon(":/icons/tool_cut.svg"), QString());
    moveAction->setToolTip(tr("Cut"));
    QAction *pasteAction = m_toolBar->addAction(QIcon(":/icons/tool_paste.svg"), QString());
    pasteAction->setToolTip(tr("Paste"));
    QAction *deleteAction = m_toolBar->addAction(QIcon(":/icons/tool_delete.svg"), QString());
    deleteAction->setToolTip(tr("Delete"));
    QAction *refreshAction = m_toolBar->addAction(QIcon(":/icons/tool_refresh.svg"), QString());
    refreshAction->setToolTip(tr("Refresh"));
    m_toolBar->addSeparator();
    m_trashAction = m_toolBar->addAction(QIcon(":/icons/trash.png"), QString());
    m_trashAction->setToolTip(tr("Trash"));

    connect(m_backAction, &QAction::triggered, this, &PanelWidget::navigateBack);
    connect(m_forwardAction, &QAction::triggered, this, &PanelWidget::navigateForward);
    connect(m_upAction, &QAction::triggered, this, &PanelWidget::goToParent);
    connect(copyAction, &QAction::triggered, this, &PanelWidget::copySelected);
    connect(moveAction, &QAction::triggered, this, &PanelWidget::moveSelected);
    connect(pasteAction, &QAction::triggered, this, &PanelWidget::pasteClipboard);
    connect(deleteAction, &QAction::triggered, this, &PanelWidget::deleteSelected);
    connect(refreshAction, &QAction::triggered, this, &PanelWidget::refreshDirectory);
    connect(m_trashAction, &QAction::triggered, this, &PanelWidget::openTrash);

    m_layout->insertWidget(0, m_toolBar);
}

void PanelWidget::onDirectoryChanged(const QString &path)
{
    QDir dir(path);
    if (dir.exists()) setDirectory(path);
}

void PanelWidget::onItemDoubleClicked(const QModelIndex &index)
{
    QModelIndex src = mapToSource(index);
    QString path = m_fileModel->filePath(src);
    if (m_fileModel->isDir(src)) {
        setDirectory(path);
    } else if (ArchiveContent::isArchiveFile(path)) {
        // Archives open as browsable folders: preview entries, extract a
        // selection.
        ArchiveBrowserDialog *dlg = new ArchiveBrowserDialog(path, currentDirectory(), this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    } else {
        openFile(path);
    }
}

static bool isScriptFile(const QString &path)
{
    QString lower = path.toLower();
    return lower.endsWith(".sh") || lower.endsWith(".bash") ||
           lower.endsWith(".py") || lower.endsWith(".pl") ||
           lower.endsWith(".rb") || lower.endsWith(".js") ||
           lower.endsWith(".lua") || lower.endsWith(".php") ||
           lower.endsWith(".awk") || lower.endsWith(".fish");
}

void PanelWidget::openFile(const QString &path)
{
    QFileInfo fi(path);
    if (!fi.isFile()) return;

    if (isScriptFile(path)) {
        // Run script in terminal
        if (QProcess::startDetached("gnome-terminal", {"--", "bash", "-c", QString("'%1'; exec bash").arg(path)}))
            return;
        if (QProcess::startDetached("konsole", {"--hold", "-e", "bash", "-c", QString("'%1'; exec bash").arg(path)}))
            return;
        if (QProcess::startDetached("xterm", {"-hold", "-e", "bash", "-c", QString("'%1'; exec bash").arg(path)}))
            return;
    } else if (fi.isExecutable()) {
        QProcess::startDetached(path);
    } else {
        QProcess::startDetached("xdg-open", {path});
    }
}

void PanelWidget::onContextMenuRequested(const QPoint &point)
{
    QModelIndex idx = m_fileView->indexAt(point);
    QModelIndex srcIdx = mapToSource(idx);
    m_openAction->setEnabled(idx.isValid() && !m_fileModel->isDir(srcIdx));
    m_openWithAction->setEnabled(idx.isValid() && !m_fileModel->isDir(srcIdx));
    m_openInEditorAction->setEnabled(idx.isValid() && !m_fileModel->isDir(srcIdx));

    // Enable/disable ZIP action based on whether we have selected files/directories
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    m_zipAction->setEnabled(!selected.isEmpty());
    m_renameAction->setEnabled(selected.size() == 1);

    // Enable/disable UNZIP action based on whether selected file is an archive
    bool isArchive = false;
    if (!selected.isEmpty()) {
        QModelIndex srcSel = mapToSource(selected.first());
        QString filePath = m_fileModel->filePath(srcSel);
        QFileInfo fileInfo(filePath);
        QString ext = fileInfo.suffix().toLower();
        QString baseName = fileInfo.completeBaseName().toLower();
        bool isCompoundTar = (baseName.endsWith(".tar") && (ext == "gz" || ext == "bz2"));
        isArchive = (ext == "zip" || ext == "rar" || ext == "7z" || ext == "tar" || isCompoundTar);
    }
    m_unzipAction->setEnabled(isArchive);

    // Restore action: only visible when inside trash and items are selected
    bool inTrash = isInTrash();
    m_restoreAction->setVisible(inTrash);
    m_restoreAction->setEnabled(inTrash && !selected.isEmpty());

    // Selection-dependent actions
    bool hasSelection = !selected.isEmpty();
    m_copyAction->setEnabled(hasSelection);
    m_moveAction->setEnabled(hasSelection);
    m_deleteAction->setEnabled(hasSelection);

    // Paste: enabled if our clipboard or the system clipboard has file paths
    const QMimeData *sysClip = QApplication::clipboard()->mimeData();
    m_pasteAction->setEnabled(!s_clipboardPaths.isEmpty()
                              || (sysClip && sysClip->hasFormat("text/uri-list")));

    m_contextMenu->popup(m_fileView->mapToGlobal(point));
}

void PanelWidget::openSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString path = m_fileModel->filePath(mapToSource(selected.first()));
    openFile(path);
}

void PanelWidget::openSelectedWith()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString filePath = m_fileModel->filePath(mapToSource(selected.first()));
    QString program = QFileDialog::getOpenFileName(this, tr("Choose program"));
    if (!program.isEmpty())
        QProcess::startDetached(program, {filePath});
}

void PanelWidget::openInEditor()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString filePath = m_fileModel->filePath(mapToSource(selected.first()));
    TextEditorWindow *editor = new TextEditorWindow(filePath);
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->show();
}

QStringList PanelWidget::selectedFilePaths() const
{
    QStringList paths;
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    for (const QModelIndex &idx : selected) {
        paths.append(m_fileModel->filePath(mapToSource(idx)));
    }
    return paths;
}

QModelIndex PanelWidget::mapToSource(const QModelIndex &proxyIndex) const
{
    return m_proxyModel ? m_proxyModel->mapToSource(proxyIndex) : proxyIndex;
}

// Build a system-clipboard payload that other file managers understand:
// standard text/uri-list plus the KDE and GNOME cut conventions.
static QMimeData *makeClipboardMime(const QStringList &paths, bool cut)
{
    auto *mime = new QMimeData();
    QList<QUrl> urls;
    for (const QString &path : paths)
        urls.append(QUrl::fromLocalFile(path));
    mime->setUrls(urls);
    mime->setData("application/x-kde-cutselection", cut ? "1" : "0");
    QByteArray gnome = cut ? "cut" : "copy";
    for (const QUrl &url : urls)
        gnome += '\n' + url.toString(QUrl::FullyEncoded).toUtf8();
    mime->setData("x-special/gnome-copied-files", gnome);
    return mime;
}

void PanelWidget::copySelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    s_clipboardPaths.clear();
    s_cutMode = false;
    for (const QModelIndex &idx : selected)
        s_clipboardPaths.append(m_fileModel->filePath(mapToSource(idx)));
    QApplication::clipboard()->setMimeData(makeClipboardMime(s_clipboardPaths, false));
}

void PanelWidget::moveSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    s_clipboardPaths.clear();
    s_cutMode = true;
    for (const QModelIndex &idx : selected)
        s_clipboardPaths.append(m_fileModel->filePath(mapToSource(idx)));
    QApplication::clipboard()->setMimeData(makeClipboardMime(s_clipboardPaths, true));
}

void PanelWidget::pasteClipboard()
{
    QStringList paths = s_clipboardPaths;
    bool cut = s_cutMode;

    // Nothing internal? Fall back to the system clipboard so files copied
    // from other file managers can be pasted here.
    if (paths.isEmpty()) {
        const QMimeData *mime = QApplication::clipboard()->mimeData();
        if (mime && mime->hasFormat("text/uri-list")) {
            for (const QUrl &url : mime->urls())
                if (url.isLocalFile()) paths.append(url.toLocalFile());
            if (mime->hasFormat("application/x-kde-cutselection"))
                cut = mime->data("application/x-kde-cutselection") == "1";
            else if (mime->hasFormat("x-special/gnome-copied-files"))
                cut = mime->data("x-special/gnome-copied-files").startsWith("cut");
        }
    }
    if (paths.isEmpty()) return;

    QString destDir = currentDirectory();
    startFileOp(cut ? FileOpWorker::Move : FileOpWorker::Copy, paths, destDir);
    if (cut) { s_clipboardPaths.clear(); s_cutMode = false; }
}

void PanelWidget::deleteSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;

    // Shift+Delete → permanent delete, bypass the trash.
    // Inside trash → always permanent (items are already trashed).
    bool permanent = isInTrash()
        || (QApplication::keyboardModifiers() & Qt::ShiftModifier) != 0;

    QStringList paths;
    int dirCount = 0, fileCount = 0;
    for (const QModelIndex &idx : selected) {
        QString path = m_fileModel->filePath(mapToSource(idx));
        paths.append(path);
        if (QFileInfo(path).isDir()) dirCount++; else fileCount++;
    }

    QString msg;
    if (paths.size() == 1) {
        QFileInfo fi(paths[0]);
        if (permanent)
            msg = tr("Are you sure you want to permanently delete \"%1\"?\nThis cannot be undone.")
                      .arg(fi.fileName());
        else
            msg = tr("Are you sure you want to move \"%1\" to trash?").arg(fi.fileName());
        if (fi.isDir())
            msg += permanent
                ? tr("\n\nThis will permanently delete this folder and all its contents.")
                : tr("\n\nThis will move this folder and all its contents to trash.");
    } else {
        if (permanent)
            msg = tr("Are you sure you want to permanently delete %1 item(s)?\nThis cannot be undone.")
                      .arg(paths.size());
        else
            msg = tr("Are you sure you want to move %1 item(s) to trash?").arg(paths.size());
        if (dirCount > 0) msg += tr("\n%1 folder(s)").arg(dirCount);
        if (fileCount > 0) msg += tr("\n%1 file(s)").arg(fileCount);
    }

    QMessageBox msgBox(this);
    msgBox.setWindowTitle(permanent ? tr("Permanent Delete") : tr("Move to Trash"));
    msgBox.setText(msg);
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    msgBox.setDefaultButton(QMessageBox::No);
    msgBox.button(QMessageBox::Yes)->setText(permanent ? tr("Delete Permanently")
                                                       : tr("Move to Trash"));
    if (msgBox.exec() != QMessageBox::Yes) return;
    startFileOp(FileOpWorker::Delete, paths, QString(), permanent);
}

void PanelWidget::renameSelected()
{
    QModelIndexList selected = m_fileView->selectionModel()->selectedRows(0);
    if (selected.isEmpty()) return;
    QString oldPath = m_fileModel->filePath(mapToSource(selected.first()));
    QFileInfo fi(oldPath);

    RenameDialog dlg(oldPath, this);
    if (dlg.exec() != QDialog::Accepted) return;
    QString newName = dlg.newName();
    if (newName.isEmpty() || newName == fi.fileName()) return;
    QString newPath = fi.absolutePath() + "/" + newName;
    QFile f(oldPath);
    if (f.rename(newPath)) {
        refreshDirectory();
    } else {
        QString reason = f.errorString();
        if (reason.isEmpty())
            reason = tr("The name may already be in use or you lack permission.");
        QMessageBox::warning(this, tr("Error"),
            tr("Failed to rename \"%1\".\n%2").arg(fi.fileName()).arg(reason));
    }
}

void PanelWidget::onFilesDropped(const QStringList &paths, const QString &targetDir, Qt::DropAction action)
{
    bool isMove = (action == Qt::MoveAction);
    startFileOp(isMove ? FileOpWorker::Move : FileOpWorker::Copy, paths, targetDir);
}

void PanelWidget::createDirectory()
{
    CreateDirDialog dlg(currentDirectory(), this);
    if (dlg.exec() != QDialog::Accepted) return;
    QString name = dlg.dirName();
    if (!name.isEmpty()) {
        QString fullPath = QDir(currentDirectory()).absoluteFilePath(name);
        if (m_fileOpService->createDirectory(fullPath, this)) {
            refreshDirectory();
        }
    }
}

void PanelWidget::createFile()
{
    bool ok = false;
    QString name = InputDialog::getText(tr("New File"), tr("File name:"),
                                        QString(), &ok, this);
    if (!ok || name.trimmed().isEmpty()) return;
    QString fullPath = QDir(currentDirectory()).absoluteFilePath(name.trimmed());
    if (m_fileOpService->createFile(fullPath, this)) {
        refreshDirectory();
    }
}

void PanelWidget::startFileOp(int mode, const QStringList &sources, const QString &destDir,
                              bool permanent)
{
    if (sources.isEmpty()) return;
    if (m_opThread && m_opThread->isRunning()) {
        QMessageBox::information(this, tr("Busy"),
            tr("Another operation is already running. Please wait."));
        return;
    }

    QString verb = (mode == FileOpWorker::Copy) ? tr("Copying")
                 : (mode == FileOpWorker::Move) ? tr("Moving")
                 : tr("Deleting");

    m_opFailures.clear();
    m_opThread = new QThread(this);
    auto *worker = new FileOpWorker;
    worker->setRequest(static_cast<FileOpWorker::Mode>(mode), sources, destDir, permanent);
    worker->moveToThread(m_opThread);
    m_opWorker = worker;

    connect(m_opThread, &QThread::started, worker, &FileOpWorker::run);
    connect(worker, &FileOpWorker::progress, this,
            [this, verb](int done, int total, const QString &cur) {
                emit statusProgress(tr("%1: %2 (%3/%4)").arg(verb, cur).arg(done).arg(total),
                                    done, total);
            });
    connect(worker, &FileOpWorker::overwriteRequested, this, &PanelWidget::askOverwrite);
    connect(worker, &FileOpWorker::failure, this,
            [this](const QString &path, const QString &reason) {
                m_opFailures.append({path, reason});
            });
    connect(worker, &FileOpWorker::finished, this, &PanelWidget::onFileOpFinished);
    connect(worker, &FileOpWorker::finished, m_opThread, &QThread::quit);
    connect(worker, &FileOpWorker::finished, worker, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, m_opThread, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, this, [this]() {
        m_opThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
        m_opWorker = nullptr;
    });

    emit statusProgress(tr("%1...").arg(verb), 0, 0);
    m_opThread->start();
}

void PanelWidget::askOverwrite(const QString &destPath)
{
    auto *worker = qobject_cast<FileOpWorker *>(sender());
    if (!worker) return;
    QFileInfo fi(destPath);
    QMessageBox::StandardButton ans = QMessageBox::question(
        this, tr("Overwrite"),
        tr("\"%1\" already exists. Overwrite?").arg(fi.fileName()),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
    int reply = (ans == QMessageBox::Yes) ? 0 : (ans == QMessageBox::No) ? 1 : 2;
    QMetaObject::invokeMethod(worker, "overwriteReply", Qt::QueuedConnection,
                              Q_ARG(int, reply));
}

void PanelWidget::onFileOpFinished(int success, int failed, bool cancelled)
{
    Q_UNUSED(success);
    emit statusProgressFinished();
    m_opWorker = nullptr;
    if (cancelled && m_opFailures.isEmpty()) {
        // The user cancelled a still-clean operation — no failure report.
        refreshDirectory();
        return;
    }
    if (!m_opFailures.isEmpty()) {
        Q_UNUSED(failed);
        int n = m_opFailures.size();
        QString detail;
        for (const FileOpFailure &fr : m_opFailures)
            detail += tr("- %1: %2\n").arg(fr.path).arg(fr.reason);
        QMessageBox::warning(this, tr("Operation incomplete"),
            tr("%n item(s) could not be processed:\n", "", n) + detail.left(3000));
        m_opFailures.clear();
    }
    refreshDirectory();
}

void PanelWidget::startZipWorker(const QString &zipFileName, const QStringList &filePaths)
{
    if (m_opThread && m_opThread->isRunning()) {
        QMessageBox::information(this, tr("Busy"),
            tr("Another operation is already running. Please wait."));
        return;
    }

    m_opThread = new QThread(this);
    auto *worker = new ArchiveWorker;
    worker->setRequestZip(zipFileName, filePaths);
    worker->moveToThread(m_opThread);
    m_opWorker = worker;

    connect(m_opThread, &QThread::started, worker, &ArchiveWorker::run);
    connect(worker, &ArchiveWorker::progress, this,
            [this](int done, int total, const QString &cur) {
                emit statusProgress(tr("Creating ZIP: %1 (%2/%3)").arg(cur).arg(done).arg(total),
                                    done, total);
            });
    connect(worker, &ArchiveWorker::finished, this,
            [this](bool success, bool cancelled, const QString &errorDetail) {
                emit statusProgressFinished();
                m_opWorker = nullptr;
                if (cancelled) {
                    QMessageBox::information(this, tr("Cancelled"), tr("ZIP creation cancelled."));
                } else if (success) {
                    QMessageBox::information(this, tr("Success"), tr("ZIP file created successfully!"));
                } else {
                    QMessageBox::critical(this, tr("Error"),
                        errorDetail.isEmpty() ? tr("Failed to create ZIP file.") : errorDetail);
                }
                refreshDirectory();
            });
    connect(worker, &ArchiveWorker::finished, m_opThread, &QThread::quit);
    connect(worker, &ArchiveWorker::finished, worker, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, m_opThread, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, this, [this]() {
        m_opThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
        m_opWorker = nullptr;
    });

    emit statusProgress(tr("Creating ZIP archive..."), 0, 0);
    m_opThread->start();
}

void PanelWidget::startExtractWorker(const QString &filePath, const QString &targetDir,
                                     bool overwrite, const QString &ext, const QString &compoundExt)
{
    if (m_opThread && m_opThread->isRunning()) {
        QMessageBox::information(this, tr("Busy"),
            tr("Another operation is already running. Please wait."));
        return;
    }

    m_opThread = new QThread(this);
    auto *worker = new ArchiveWorker;
    worker->setRequestExtract(filePath, targetDir, overwrite, ext, compoundExt);
    worker->moveToThread(m_opThread);
    m_opWorker = worker;

    connect(m_opThread, &QThread::started, worker, &ArchiveWorker::run);
    connect(worker, &ArchiveWorker::progress, this,
            [this](int done, int total, const QString &cur) {
                Q_UNUSED(done); Q_UNUSED(total);
                emit statusProgress(cur, 0, 0);
            });
    connect(worker, &ArchiveWorker::finished, this,
            [this](bool success, bool cancelled, const QString &errorDetail) {
                emit statusProgressFinished();
                m_opWorker = nullptr;
                if (cancelled) {
                    QMessageBox::information(this, tr("Cancelled"), tr("Extraction cancelled."));
                } else if (success) {
                    QMessageBox::information(this, tr("Success"), tr("Archive extracted successfully!"));
                } else {
                    QMessageBox::warning(this, tr("Error"),
                        tr("Failed to extract archive.\n%1").arg(errorDetail));
                }
                refreshDirectory();
            });
    connect(worker, &ArchiveWorker::finished, m_opThread, &QThread::quit);
    connect(worker, &ArchiveWorker::finished, worker, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, m_opThread, &QObject::deleteLater);
    connect(m_opThread, &QThread::finished, this, [this]() {
        m_opThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
        m_opWorker = nullptr;
    });

    emit statusProgress(tr("Extracting archive..."), 0, 0);
    m_opThread->start();
}

void PanelWidget::refreshDirectory()
{
    QString currentPath = currentDirectory();

    // QFileSystemModel watches the filesystem and re-reads changed
    // directories on its own, so the old forced re-population
    // (setRootPath("") round-trip) — a full re-scan after every operation —
    // is unnecessary. Only the size caches need attention: evict entries
    // whose directory changed since they were computed.
    const QFileInfoList subdirs = QDir(currentPath)
        .entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &fi : subdirs) {
        const QString path = fi.absoluteFilePath();
        auto mt = m_mtimeCache.constFind(path);
        if (mt != m_mtimeCache.constEnd()
            && fi.lastModified().toMSecsSinceEpoch() != *mt) {
            m_sizeCache.remove(path);
            m_mtimeCache.erase(mt);
            m_sizeCacheOrder.removeAll(path);
            m_dirSizes.remove(path);
        }
    }

    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(currentPath)));
}

void PanelWidget::navigateBack()
{
    // Real history navigation. addNavigationHistory keeps the current
    // directory on top of the back stack, so pop it first, then step to the
    // previous entry (which becomes the current directory).
    if (!canNavigateBack()) return;
    m_navigationBackHistory.pop();               // drop the current directory
    const QString prev = m_navigationBackHistory.pop();
    m_navigationForwardHistory.push(currentDirectory());
    showDirectory(prev);
}

void PanelWidget::navigateForward()
{
    if (!canNavigateForward()) return;
    const QString next = m_navigationForwardHistory.pop();
    m_navigationBackHistory.push(currentDirectory());
    showDirectory(next);
}

// Type-to-filter: empty text clears the filter and hides the box.
void PanelWidget::applyFilter(const QString &text)
{
    m_proxyModel->setFilterText(text);
    if (text.isEmpty())
        m_filterEdit->hide();
}

// Numpad +/-: select (or deselect) every entry matching a wildcard mask.
void PanelWidget::selectByMask(bool select)
{
    QSettings settings("TotalCommander", "TotalCommander");
    const QString lastMask = settings.value("ui/selectMask", "*").toString();
    bool ok = false;
    const QString mask = InputDialog::getText(
        select ? tr("Select by Mask") : tr("Deselect by Mask"),
        tr("Mask (wildcards, e.g. *.jpg):"),
        lastMask, &ok, this);
    if (!ok || mask.isEmpty()) return;
    settings.setValue("ui/selectMask", mask);

    const QRegularExpression re =
        QRegularExpression::fromWildcard(mask, Qt::CaseInsensitive);
    QItemSelectionModel *sel = m_fileView->selectionModel();
    const QItemSelectionModel::SelectionFlags flags =
        select ? QItemSelectionModel::Select : QItemSelectionModel::Deselect;
    int matched = 0;
    for (int r = 0; r < m_proxyModel->rowCount(); ++r) {
        const QModelIndex proxyIdx = m_proxyModel->index(r, 0);
        const QString name = m_fileModel->fileName(mapToSource(proxyIdx));
        if (!re.match(name).hasMatch()) continue;
        sel->select(proxyIdx, flags | QItemSelectionModel::Rows);
        matched++;
    }
}

// Backspace: step up one directory level — a new navigation, so the forward
// history is discarded.
void PanelWidget::goToParent()
{
    QDir dir(currentDirectory());
    if (dir.cdUp())
        setDirectory(dir.absolutePath());
}

void PanelWidget::showDirectory(const QString &path)
{
    // Filters do not survive a directory change.
    if (m_filterEdit) {
        m_filterEdit->blockSignals(true);
        m_filterEdit->clear();
        m_filterEdit->blockSignals(false);
        m_filterEdit->hide();
        m_proxyModel->setFilterText(QString());
    }
    m_fileModel->setRootPath(path);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(path)));
    m_pathEdit->setText(path);
    emit directoryChanged(path);
    updateNavButtonState();
}

void PanelWidget::updateNavButtonState()
{
    if (m_backAction) m_backAction->setEnabled(canNavigateBack());
    if (m_forwardAction) m_forwardAction->setEnabled(canNavigateForward());
}



void PanelWidget::toggleHiddenFiles()
{
    m_showHiddenFiles = !m_showHiddenFiles;
    m_fileModel->setFilter(m_showHiddenFiles
        ? QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden
        : QDir::AllEntries | QDir::NoDotAndDotDot);
    // Force filter refresh by resetting root path
    QString path = currentDirectory();
    m_fileModel->setRootPath("");
    m_fileModel->setRootPath(path);
    m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(path)));
}

// Directly sets the workers' atomic cancel flags — safe to call from the
// GUI thread while the workers are running.
void PanelWidget::cancelCurrentOperation()
{
    if (auto *fop = qobject_cast<FileOpWorker *>(m_opWorker))
        fop->cancel();
    else if (auto *aw = qobject_cast<ArchiveWorker *>(m_opWorker))
        aw->cancel();
    m_dirSizeStop.storeRelaxed(1);
}

void PanelWidget::computeDirSizes()
{
    // Real toggle: the second invocation hides the sizes column again.
    if (m_showDirSizes) {
        m_showDirSizes = false;
        m_dirSizes.clear();
        m_fileView->viewport()->update();
        emit statusProgressFinished();
        return;
    }

    // If already running, just refresh the view to show current sizes
    if (m_sizeThread && m_sizeThread->isRunning()) {
        m_fileView->viewport()->update();
        return;
    }

    m_showDirSizes = true;

    // Collect immediate subdirectories of the current directory
    QStringList dirs;
    QDir cur(currentDirectory());
    for (const QFileInfo &fi : cur.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        dirs.append(fi.absoluteFilePath());
    }
    if (dirs.isEmpty()) {
        m_fileView->viewport()->update();
        return;
    }

    // Check cache first — only compute uncached dirs
    QStringList dirsToCompute;
    for (const QString &dir : dirs) {
        if (m_sizeCache.contains(dir)) {
            m_dirSizes[dir] = m_sizeCache.value(dir);
        } else {
            dirsToCompute.append(dir);
        }
    }
    if (!dirsToCompute.isEmpty()) {
        m_fileView->viewport()->update();
    }

    if (dirsToCompute.isEmpty()) {
        // All cached — just refresh
        m_fileView->viewport()->update();
        return;
    }

    m_sizeThread = new QThread(this);
    DirSizeWorker *worker = new DirSizeWorker;
    worker->dirs = dirsToCompute;
    m_dirSizeStop.storeRelaxed(0);
    worker->stopFlag = &m_dirSizeStop;
    worker->moveToThread(m_sizeThread);

    connect(m_sizeThread, &QThread::started, worker, &DirSizeWorker::run);
    connect(worker, &DirSizeWorker::dirDone, this, [this](const QString &dir, qint64 size){
        m_dirSizes[dir] = size;
        rememberSize(dir, size);
        m_fileView->viewport()->update();
    });
    connect(worker, &DirSizeWorker::dirProgress, this,
        [this](int done, int total) {
            emit statusProgress(tr("Calculating directory sizes... (%1/%2)")
                                    .arg(done).arg(total),
                                done, total);
        });
    connect(worker, &DirSizeWorker::finished, this, [this](){
        emit statusProgressFinished();
        m_fileView->viewport()->update();
        // Signal to refresh the column
        m_fileModel->setRootPath(currentDirectory());
        m_fileView->setRootIndex(m_proxyModel->mapFromSource(m_fileModel->index(currentDirectory())));
    });
    connect(worker, &DirSizeWorker::finished, m_sizeThread, &QThread::quit);
    connect(worker, &DirSizeWorker::finished, worker, &QObject::deleteLater);
    connect(m_sizeThread, &QThread::finished, m_sizeThread, &QObject::deleteLater);
    connect(m_sizeThread, &QThread::finished, this, [this]() {
        m_sizeThread = nullptr; // thread object is deleteLater'd; avoid dangling pointer
    });

    emit statusProgress(tr("Calculating directory sizes..."), 0, 0);
    m_sizeThread->start();
}

void PanelWidget::loadSizeCache()
{
    QSettings settings("TotalCommander", "TotalCommander");
    int count = settings.beginReadArray("sizes");
    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        QString path = settings.value("path").toString();
        qint64 sz = settings.value("size").toLongLong();
        qint64 mtime = settings.value("mtime").toLongLong();
        if (path.isEmpty()) continue;

        QFileInfo fi(path);
        // Reject stale entries: directory gone or modified since cached.
        if (!fi.exists() || fi.lastModified().toMSecsSinceEpoch() != mtime)
            continue;

        m_sizeCache.insert(path, sz);
        m_mtimeCache.insert(path, mtime);
        m_sizeCacheOrder.append(path);
    }
    settings.endArray();
}

void PanelWidget::rememberSize(const QString &dir, qint64 size)
{
    if (!m_sizeCache.contains(dir)) {
        m_sizeCacheOrder.append(dir);
    }
    m_sizeCache.insert(dir, size);
    qint64 mt = QFileInfo(dir).lastModified().toMSecsSinceEpoch();
    m_mtimeCache.insert(dir, mt);

    // Bounded: drop oldest entries when the cache exceeds 500.
    while (m_sizeCache.size() > 500 && !m_sizeCacheOrder.isEmpty()) {
        QString oldest = m_sizeCacheOrder.takeFirst();
        m_sizeCache.remove(oldest);
        m_mtimeCache.remove(oldest);
    }
}

void PanelWidget::saveSizeCache()
{
    QSettings settings("TotalCommander", "TotalCommander");
    settings.remove("sizes");
    settings.beginWriteArray("sizes");
    int idx = 0;
    for (const QString &path : m_sizeCacheOrder) {
        if (!m_sizeCache.contains(path)) continue;
        settings.setArrayIndex(idx++);
        settings.setValue("path", path);
        settings.setValue("size", m_sizeCache.value(path));
        settings.setValue("mtime", m_mtimeCache.value(path));
    }
    settings.endArray();
}

void PanelWidget::addNavigationHistory(const QString &path)
{
    if (m_navigationBackHistory.isEmpty() || m_navigationBackHistory.top() != path) {
        m_navigationBackHistory.push(path);
        // Bound the history so a long session cannot grow it without limit.
        while (m_navigationBackHistory.size() > 100)
            m_navigationBackHistory.remove(0);
    }
    m_navigationForwardHistory.clear();
    updateNavButtonState();
}

bool PanelWidget::canNavigateBack() { return m_navigationBackHistory.size() > 1; }
bool PanelWidget::canNavigateForward() { return !m_navigationForwardHistory.isEmpty(); }

void PanelWidget::setDirectory(const QString &path)
{
    QDir dir(path);
    if (dir.exists()) {
        addNavigationHistory(path);  // new navigation: clears forward history
        showDirectory(path);
    }
}

QString PanelWidget::currentDirectory() const { return m_pathEdit->text(); }

QString PanelWidget::currentFilePath() const
{
    const QModelIndexList sel = m_fileView->selectionModel()->selectedRows(0);
    const QModelIndex proxyIdx = sel.isEmpty()
        ? m_fileView->selectionModel()->currentIndex() : sel.first();
    if (!proxyIdx.isValid()) return QString();
    const QModelIndex src = mapToSource(proxyIdx);
    if (m_fileModel->isDir(src)) return QString();
    return m_fileModel->filePath(src);
}

QIcon PanelWidget::getFileIcon(const QString &filePath)
{
    return iconForCategory(categoryFor(QFileInfo(filePath)));
}

void PanelWidget::reloadFileColors(const QMap<QString, QColor> &colors)
{
    m_userColors = colors;
    m_fileView->viewport()->update();
}

void PanelWidget::reloadFonts(int menuSize, bool menuBold, int toolbarSize, bool toolbarBold,
                               int fileListSize, bool fileListBold)
{
    Q_UNUSED(menuSize);
    Q_UNUSED(menuBold);
    Q_UNUSED(toolbarSize);
    Q_UNUSED(toolbarBold);
    Q_UNUSED(fileListSize);
    Q_UNUSED(fileListBold);

    // Update file list font via the main window's stylesheet mechanism
    // The actual application happens in MainWindow::applySettingsToUI()
    // Here we just trigger a viewport refresh
    m_fileView->viewport()->update();
}

QColor PanelWidget::getFileColor(const QString &filePath)
{
    QFileInfo fi(filePath);
    // User override takes precedence, keyed by the category label.
    QString key = getFileType(filePath).toLower();
    auto it = m_userColors.find(key);
    if (it != m_userColors.end()) return *it;
    return colorForCategory(categoryFor(fi));
}

QString PanelWidget::getFileType(const QString &filePath)
{
    switch (categoryFor(QFileInfo(filePath))) {
    case CatDir:     return tr("Directory");
    case CatImage:   return tr("Image");
    case CatPdf:     return tr("PDF");
    case CatDoc:     return tr("Document");
    case CatArchive: return tr("Archive");
    case CatExe:     return tr("Executable");
    case CatAudio:   return tr("Audio");
    case CatVideo:   return tr("Video");
    case CatCode:    return tr("Code");
    default:         return tr("File");
    }
}

QByteArray PanelWidget::headerState() const
{
    return m_fileView->header()->saveState();
}

void PanelWidget::restoreHeaderState(const QByteArray &state)
{
    m_fileView->header()->restoreState(state);
}

void PanelWidget::setColumnWidth(int section, int size)
{
    m_fileView->setColumnWidth(section, size);
}
