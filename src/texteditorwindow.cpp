#include "texteditorwindow.h"
#include "largefileviewer.h"
#include "markdownrenderer.h"
#include "fontmanager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMenuBar>
#include <QMenu>
#include <QStatusBar>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QFileDialog>
#include <QScrollBar>
#include <QApplication>
#include <QLineEdit>
#include <QFont>
#include <QTextCursor>
#include <QTextBlock>
#include <QInputDialog>
#include <QActionGroup>
#include <QStringDecoder>
#include <QStringEncoder>
#include "inputdialog.h"

static constexpr qint64 BINARY_CHECK_SIZE = 4096;           // first 4 KB for binary detection
static constexpr qint64 MAX_WARN_SIZE = 500LL * 1024 * 1024; // 500 MB warning

namespace {
struct EncodingEntry { const char *id; const char *label; };
// Encodings offered in the Encoding menu, in display order.
const EncodingEntry kEncodings[] = {
    { "UTF-8",        QT_TRANSLATE_NOOP("TextEditorWindow", "UTF-8") },
    { "UTF-8-BOM",    QT_TRANSLATE_NOOP("TextEditorWindow", "UTF-8 with BOM") },
    { "UTF-16LE",     QT_TRANSLATE_NOOP("TextEditorWindow", "UTF-16 LE") },
    { "UTF-16BE",     QT_TRANSLATE_NOOP("TextEditorWindow", "UTF-16 BE") },
    { "GB18030",      QT_TRANSLATE_NOOP("TextEditorWindow", "GB18030 (Simplified Chinese)") },
    { "GBK",          QT_TRANSLATE_NOOP("TextEditorWindow", "GBK (Simplified Chinese)") },
    { "Big5",         QT_TRANSLATE_NOOP("TextEditorWindow", "Big5 (Traditional Chinese)") },
    { "Shift-JIS",    QT_TRANSLATE_NOOP("TextEditorWindow", "Shift-JIS (Japanese)") },
    { "EUC-KR",       QT_TRANSLATE_NOOP("TextEditorWindow", "EUC-KR (Korean)") },
    { "windows-1252", QT_TRANSLATE_NOOP("TextEditorWindow", "Windows-1252 (Western)") },
    { "ISO-8859-1",   QT_TRANSLATE_NOOP("TextEditorWindow", "ISO-8859-1 (Latin-1)") },
};
} // namespace

TextEditorWindow::TextEditorWindow(const QString &filePath, QWidget *parent)
    : QMainWindow(parent)
    , m_filePath(filePath)
    , m_fileSize(0)
    , m_binary(false)
    , m_largeFile(false)
    , m_modified(false)
    , m_isMarkdown(false)
    , m_showRendered(true)
    , m_renderedView(nullptr)
    , m_toggleViewAction(nullptr)
    , m_findBar(nullptr)
    , m_fontSize(11)
{
    QFileInfo fi(filePath);
    m_fileSize = fi.size();
    m_largeFile = (m_fileSize >= LARGE_FILE_THRESHOLD);
    m_isMarkdown = isMarkdownFile();

    setWindowTitle(fi.fileName() + QStringLiteral(" - Total Commander Editor"));
    setupUI();
    setupMenuBar();
    setupStatusBar();
    setupShortcuts();
    loadFile();
}

TextEditorWindow::~TextEditorWindow() = default;

// ---------------------------------------------------------------------------
// Close guard
// ---------------------------------------------------------------------------

void TextEditorWindow::closeEvent(QCloseEvent *event)
{
    if (!m_modified) {
        event->accept();
        return;
    }
    QMessageBox::StandardButton ans = QMessageBox::question(
        this, tr("Unsaved Changes"),
        tr("The document has been modified. Save changes?\n%1").arg(m_filePath),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);
    if (ans == QMessageBox::Save) {
        saveFile();
        // Still modified (e.g. save failed or user cancelled the file dialog):
        // keep the window open so the edits are not lost.
        if (m_modified) {
            event->ignore();
            return;
        }
        event->accept();
    } else if (ans == QMessageBox::Cancel) {
        event->ignore();
    } else {
        event->accept();
    }
}

// ---------------------------------------------------------------------------
// UI setup
// ---------------------------------------------------------------------------

void TextEditorWindow::setupUI()
{
    QWidget *central = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_stack = new QStackedWidget(this);

    // --- Editor for small text files ---
    m_textEdit = new QPlainTextEdit(this);
    m_fontSize = FontManager::monospaceFontSize();
    m_textEdit->setFont(FontManager::monospaceFont(m_fontSize));
    m_textEdit->setTabStopDistance(m_textEdit->fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
    m_textEdit->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_textEdit->setReadOnly(true);
    m_stack->addWidget(m_textEdit);

    // --- Rendered Markdown view ---
    if (m_isMarkdown) {
        m_renderedView = new QTextEdit(this);
        m_renderedView->setReadOnly(true);
        m_renderedView->setLineWrapMode(QTextEdit::WidgetWidth);
        m_stack->addWidget(m_renderedView);
    }

    // --- Viewer for large files ---
    m_largeViewer = nullptr;

    layout->addWidget(m_stack);
    setCentralWidget(central);
    resize(900, 650);

    // Center on parent window if available
    if (parentWidget()) {
        QRect parentRect = parentWidget()->geometry();
        int x = parentRect.x() + (parentRect.width() - width()) / 2;
        int y = parentRect.y() + (parentRect.height() - height()) / 2;
        move(x, y);
    }
}

void TextEditorWindow::setupMenuBar()
{
    // --- File menu ---
    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));

    m_saveAction = fileMenu->addAction(tr("&Save"));
    m_saveAction->setShortcut(QKeySequence::Save);
    m_saveAction->setEnabled(false);
    connect(m_saveAction, &QAction::triggered, this, &TextEditorWindow::saveFile);

    m_saveAsAction = fileMenu->addAction(tr("Save &As..."));
    m_saveAsAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    connect(m_saveAsAction, &QAction::triggered, this, &TextEditorWindow::saveFileAs);

    fileMenu->addSeparator();

    QAction *closeAction = fileMenu->addAction(tr("&Close"));
    closeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_W));
    connect(closeAction, &QAction::triggered, this, &QWidget::close);

    // --- Edit menu ---
    QMenu *editMenu = menuBar()->addMenu(tr("&Edit"));

    QAction *undoAction = editMenu->addAction(tr("&Undo"));
    undoAction->setShortcut(QKeySequence::Undo);
    connect(undoAction, &QAction::triggered, m_textEdit, &QPlainTextEdit::undo);

    QAction *redoAction = editMenu->addAction(tr("&Redo"));
    redoAction->setShortcut(QKeySequence::Redo);
    connect(redoAction, &QAction::triggered, m_textEdit, &QPlainTextEdit::redo);

    editMenu->addSeparator();

    QAction *selectAllAction = editMenu->addAction(tr("Select &All"));
    selectAllAction->setShortcut(QKeySequence::SelectAll);
    connect(selectAllAction, &QAction::triggered, m_textEdit, &QPlainTextEdit::selectAll);

    // --- View menu ---
    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));

    if (m_isMarkdown) {
        m_toggleViewAction = viewMenu->addAction(tr("Toggle &Raw/Rendered View"));
        m_toggleViewAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
        connect(m_toggleViewAction, &QAction::triggered, this, &TextEditorWindow::toggleView);
    }

    // --- Encoding menu ---
    m_encodingMenu = menuBar()->addMenu(tr("&Encoding"));

    QActionGroup *encGroup = new QActionGroup(this);
    encGroup->setExclusive(true);

    m_autoDetectAction = m_encodingMenu->addAction(tr("&Auto Detect"));
    m_autoDetectAction->setCheckable(true);
    m_autoDetectAction->setChecked(true);
    encGroup->addAction(m_autoDetectAction);
    connect(m_autoDetectAction, &QAction::triggered, this, [this]() {
        setEncoding(QString());
    });

    m_encodingMenu->addSeparator();

    for (const auto &e : kEncodings) {
        const QString id = QString::fromLatin1(e.id);
        QAction *action = m_encodingMenu->addAction(tr(e.label));
        action->setCheckable(true);
        action->setData(id);
        encGroup->addAction(action);
        m_encodingActions.insert(id, action);
        connect(action, &QAction::triggered, this, [this, id]() {
            setEncoding(id);
        });
    }

    // --- Search menu ---
    QMenu *searchMenu = menuBar()->addMenu(tr("&Search"));

    m_findAction = searchMenu->addAction(tr("&Find..."));
    m_findAction->setShortcut(QKeySequence::Find);
    connect(m_findAction, &QAction::triggered, this, &TextEditorWindow::findText);

    m_gotoAction = searchMenu->addAction(tr("&Go to Line..."));
    m_gotoAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
    connect(m_gotoAction, &QAction::triggered, this, &TextEditorWindow::goToLine);
}

void TextEditorWindow::setupStatusBar()
{
    m_encodingLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_encodingLabel);

    m_statusLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_statusLabel);
}

void TextEditorWindow::setupShortcuts()
{
    connect(m_textEdit, &QPlainTextEdit::modificationChanged, this, [this](bool changed) {
        m_modified = changed;
        if (!m_binary && !m_largeFile) {
            m_saveAction->setEnabled(changed);
            QString title = windowTitle();
            if (changed && !title.startsWith(QLatin1Char('*')))
                setWindowTitle(QStringLiteral("*") + title);
            else if (!changed && title.startsWith(QLatin1Char('*')))
                setWindowTitle(title.mid(1));
        }
    });

    // Ctrl+= / Ctrl++ to increase font size
    QAction *zoomInAction = new QAction(this);
    zoomInAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Equal));
    connect(zoomInAction, &QAction::triggered, this, [this]() {
        if (m_largeFile && m_largeViewer) return;
        m_fontSize = qMin(m_fontSize + 1, 48);
        QFont f = m_textEdit->font();
        f.setPointSize(m_fontSize);
        m_textEdit->setFont(f);
    });
    addAction(zoomInAction);

    // Ctrl++ (keyboard plus key, shift+=) also increases
    QAction *zoomInAction2 = new QAction(this);
    zoomInAction2->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Plus));
    connect(zoomInAction2, &QAction::triggered, zoomInAction, &QAction::trigger);
    addAction(zoomInAction2);

    // Ctrl+- to decrease font size
    QAction *zoomOutAction = new QAction(this);
    zoomOutAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Minus));
    connect(zoomOutAction, &QAction::triggered, this, [this]() {
        if (m_largeFile && m_largeViewer) return;
        m_fontSize = qMax(m_fontSize - 1, 6);
        QFont f = m_textEdit->font();
        f.setPointSize(m_fontSize);
        m_textEdit->setFont(f);
    });
    addAction(zoomOutAction);
}

// ---------------------------------------------------------------------------
// File loading
// ---------------------------------------------------------------------------

bool TextEditorWindow::isBinary(const QByteArray &data)
{
    int nulls = 0;
    for (int i = 0; i < data.size(); ++i) {
        if (data[i] == '\0') {
            if (++nulls >= 2)
                return true;
        }
    }
    return false;
}

QString TextEditorWindow::hexDump(const QByteArray &data)
{
    QString result;
    result.reserve(data.size() * 4 + data.size() / 16 * 8);

    for (int offset = 0; offset < data.size(); offset += 16) {
        result += QStringLiteral("%1  ").arg(offset, 8, 16, QLatin1Char('0'));

        QString hexPart;
        QString asciiPart;
        int bytesInLine = qMin(16, data.size() - offset);

        for (int i = 0; i < 16; ++i) {
            if (i < bytesInLine) {
                unsigned char c = static_cast<unsigned char>(data[offset + i]);
                hexPart += QStringLiteral("%1 ").arg(c, 2, 16, QLatin1Char('0'));
                asciiPart += (c >= 32 && c <= 126) ? QChar(c) : QChar('.');
            } else {
                hexPart += QStringLiteral("   ");
            }
            if (i == 7)
                hexPart += QLatin1Char(' ');
        }

        result += hexPart;
        result += QLatin1Char('|');
        result += asciiPart;
        result += QStringLiteral("|\n");
    }
    return result;
}

// ---------------------------------------------------------------------------
// Encoding detection / conversion
// ---------------------------------------------------------------------------

QString TextEditorWindow::decodeWithEncoding(const QByteArray &data, const QString &encoding, bool *ok)
{
    // "UTF-8-BOM" is a save-side variant of UTF-8: identical for decoding.
    const QString codecName = (encoding == QLatin1String("UTF-8-BOM"))
                                  ? QStringLiteral("UTF-8") : encoding;

    QStringDecoder decoder(codecName.toUtf8().constData(), QStringConverter::Flag::Stateless);
    if (!decoder.isValid()) {
        if (ok) *ok = false;
        return QString::fromLatin1(data);
    }

    QString text = decoder(QByteArrayView(data));
    // Strip a decoded leading BOM (covers UTF-8/UTF-16/UTF-32 BOMs alike).
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    if (ok) *ok = !decoder.hasError();
    return text;
}

QString TextEditorWindow::detectEncoding(const QByteArray &data, QByteArray *bom)
{
    static const QByteArray utf32BeBom = QByteArrayLiteral("\x00\x00\xFE\xFF");
    static const QByteArray utf32LeBom = QByteArrayLiteral("\xFF\xFE\x00\x00");
    static const QByteArray utf8Bom    = QByteArrayLiteral("\xEF\xBB\xBF");
    static const QByteArray utf16LeBom = QByteArrayLiteral("\xFF\xFE");
    static const QByteArray utf16BeBom = QByteArrayLiteral("\xFE\xFF");

    // Check UTF-32 BOMs before UTF-16: UTF-32LE starts with the UTF-16LE BOM.
    if (bom) bom->clear();
    if (data.startsWith(utf32BeBom)) {
        if (bom) *bom = utf32BeBom;
        return QStringLiteral("UTF-32BE");
    }
    if (data.startsWith(utf32LeBom)) {
        if (bom) *bom = utf32LeBom;
        return QStringLiteral("UTF-32LE");
    }
    if (data.startsWith(utf8Bom)) {
        if (bom) *bom = utf8Bom;
        return QStringLiteral("UTF-8");
    }
    if (data.startsWith(utf16LeBom)) {
        if (bom) *bom = utf16LeBom;
        return QStringLiteral("UTF-16LE");
    }
    if (data.startsWith(utf16BeBom)) {
        if (bom) *bom = utf16BeBom;
        return QStringLiteral("UTF-16BE");
    }

    // No BOM: strict trial decoding. UTF-8 first (most common), then the
    // common East-Asian legacy encodings (GB18030 is a superset of
    // GBK/GB2312), and finally Latin-1, which accepts any byte sequence.
    bool ok = false;
    decodeWithEncoding(data, QStringLiteral("UTF-8"), &ok);
    if (ok) return QStringLiteral("UTF-8");

    decodeWithEncoding(data, QStringLiteral("GB18030"), &ok);
    if (ok) return QStringLiteral("GB18030");

    decodeWithEncoding(data, QStringLiteral("Big5"), &ok);
    if (ok) return QStringLiteral("Big5");

    return QStringLiteral("ISO-8859-1");
}

QByteArray TextEditorWindow::bomForEncoding(const QString &encoding)
{
    if (encoding == QLatin1String("UTF-8-BOM"))
        return QByteArrayLiteral("\xEF\xBB\xBF");
    if (encoding == QLatin1String("UTF-16LE"))
        return QByteArrayLiteral("\xFF\xFE");
    if (encoding == QLatin1String("UTF-16BE"))
        return QByteArrayLiteral("\xFE\xFF");
    return QByteArray();
}

QString TextEditorWindow::encodingDisplayName(const QString &encoding) const
{
    for (const EncodingEntry &e : kEncodings) {
        if (encoding == QLatin1String(e.id))
            return tr(e.label);
    }
    return encoding;
}

void TextEditorWindow::loadFile()
{
    // --- Warn for huge files ---
    if (m_fileSize > MAX_WARN_SIZE) {
        QMessageBox::StandardButton btn = QMessageBox::warning(
            this, tr("Large File"),
            tr("This file is %1 MB. Opening it may use a lot of memory.\n"
               "Do you want to continue?")
                .arg(m_fileSize / (1024 * 1024)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (btn != QMessageBox::Yes) {
            m_textEdit->setPlainText(tr("(File load cancelled by user.)"));
            return;
        }
    }

    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        m_textEdit->setPlainText(tr("Error: Cannot open file.\n%1").arg(file.errorString()));
        m_stack->setCurrentWidget(m_textEdit);
        return;
    }

    // --- Binary detection from first chunk ---
    QByteArray head = file.read(BINARY_CHECK_SIZE);
    m_binary = isBinary(head);
    file.seek(0);

    if (m_binary) {
        // --- Binary file: hex virtual viewer (no full load into memory) ---
        setWindowTitle(windowTitle() + QStringLiteral(" [hex]"));
        statusBar()->showMessage(tr("Binary file — read-only hex view"));
        m_textEdit->setVisible(false);
        m_saveAction->setEnabled(false);
        if (m_encodingMenu)
            m_encodingMenu->setEnabled(false);

        m_largeViewer = new LargeFileViewer(m_filePath, LargeFileViewer::HexMode, this);
        m_stack->addWidget(m_largeViewer);
        m_stack->setCurrentWidget(m_largeViewer);

        connect(m_largeViewer, &LargeFileViewer::cursorPositionChanged,
                this, &TextEditorWindow::onEditorCursorChanged);

        m_statusLabel->setText(tr("Hex | %1 lines | %2 bytes")
                                   .arg(m_largeViewer->lineCount())
                                   .arg(m_fileSize));
        return;
    }

    // --- Text file ---
    if (m_largeFile) {
        // --- Large file: use virtual viewer (read-only) ---
        setWindowTitle(windowTitle() + QStringLiteral(" [large file — view only]"));
        statusBar()->showMessage(tr("Large file — read-only view"));
        if (m_encodingMenu)
            m_encodingMenu->setEnabled(false);

        m_largeViewer = new LargeFileViewer(m_filePath, LargeFileViewer::TextMode, this);
        m_stack->addWidget(m_largeViewer);
        m_stack->setCurrentWidget(m_largeViewer);

        m_textEdit->setVisible(false);
        m_saveAction->setEnabled(false);

        // Connect cursor tracking
        connect(m_largeViewer, &LargeFileViewer::cursorPositionChanged,
                this, &TextEditorWindow::onEditorCursorChanged);

        // Surface find progress/results in the status bar
        connect(m_largeViewer, &LargeFileViewer::findResult,
                this, &TextEditorWindow::onFindResult);

        // Update status bar
        m_statusLabel->setText(tr("Line: 1 | %1 lines | %2 bytes")
                                   .arg(m_largeViewer->lineCount())
                                   .arg(m_fileSize));
    } else {
        // --- Small file: load into QPlainTextEdit (editable) ---
        statusBar()->showMessage(tr("Text file — editable"));
        m_textEdit->setReadOnly(false);
        m_textEdit->setUndoRedoEnabled(true);
        m_saveAction->setEnabled(false);
        m_stack->setCurrentWidget(m_textEdit);

        // Read the whole file and decode it in one pass: the file is below
        // the large-file threshold, and decoding in fixed-size chunks could
        // split a multi-byte character across a chunk boundary.
        applyTextData(file.readAll());
        file.close();

        // Connect cursor tracking for QPlainTextEdit
        connect(m_textEdit, &QPlainTextEdit::cursorPositionChanged, this, [this]() {
            int line = m_textEdit->textCursor().blockNumber() + 1;
            int col = m_textEdit->textCursor().columnNumber() + 1;
            m_statusLabel->setText(tr("Line: %1, Col: %2 | %3 bytes")
                                       .arg(line).arg(col).arg(m_fileSize));
        });

        m_statusLabel->setText(tr("Line: 1 | %1 bytes").arg(m_fileSize));

        // If it's a Markdown file, switch to rendered view
        if (m_isMarkdown && m_renderedView) {
            toggleView();
        }
    }
}

// ---------------------------------------------------------------------------
// Encoding selection / reload
// ---------------------------------------------------------------------------

void TextEditorWindow::applyTextData(const QByteArray &data)
{
    if (m_autoDetect) {
        m_encoding = detectEncoding(data, &m_bom);
    } else {
        m_bom = bomForEncoding(m_encoding);
    }

    m_textEdit->setPlainText(decodeWithEncoding(data, m_encoding));
    m_textEdit->document()->setModified(false);

    // Position cursor at the beginning of the file
    QTextCursor cursor = m_textEdit->textCursor();
    cursor.movePosition(QTextCursor::Start);
    m_textEdit->setTextCursor(cursor);
    m_textEdit->verticalScrollBar()->setValue(0);

    updateEncodingStatus();

    // Refresh the rendered Markdown view if it is the visible one
    if (m_isMarkdown && m_renderedView && m_showRendered && m_stack->currentWidget() == m_renderedView) {
        m_renderedView->setHtml(MarkdownRenderer::toHtml(m_textEdit->toPlainText()));
    }
}

void TextEditorWindow::reloadFromDisk()
{
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        statusBar()->showMessage(tr("Error: Cannot open file.\n%1").arg(file.errorString()), 5000);
        updateEncodingMenu();
        return;
    }
    applyTextData(file.readAll());
    updateEncodingMenu();
}

void TextEditorWindow::setEncoding(const QString &encoding)
{
    if (m_binary || m_largeFile)
        return;

    const bool autoMode = encoding.isEmpty();
    if (autoMode == m_autoDetect && (autoMode || m_encoding == encoding)) {
        updateEncodingMenu(); // nothing to change; restore the check marks
        return;
    }

    if (m_textEdit->document()->isModified()) {
        QMessageBox::StandardButton ans = QMessageBox::question(
            this, tr("Reload File"),
            tr("Switching the encoding reloads the file from disk and discards unsaved changes.\n"
               "Continue?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ans != QMessageBox::Yes) {
            updateEncodingMenu();
            return;
        }
    }

    m_autoDetect = autoMode;
    if (!autoMode)
        m_encoding = encoding;
    reloadFromDisk();
}

void TextEditorWindow::updateEncodingMenu()
{
    if (!m_encodingMenu)
        return;
    if (m_autoDetectAction)
        m_autoDetectAction->setChecked(m_autoDetect);
    for (auto it = m_encodingActions.constBegin(); it != m_encodingActions.constEnd(); ++it)
        it.value()->setChecked(!m_autoDetect && it.key() == m_encoding);
}

void TextEditorWindow::updateEncodingStatus()
{
    if (!m_encodingLabel)
        return;
    if (m_binary || m_largeFile) {
        m_encodingLabel->clear();
        return;
    }
    const QString name = encodingDisplayName(m_encoding);
    m_encodingLabel->setText(m_autoDetect ? tr("%1 (detected)").arg(name) : name);
}

// ---------------------------------------------------------------------------
// Save
// ---------------------------------------------------------------------------

bool TextEditorWindow::isMarkdownFile() const
{
    QFileInfo fi(m_filePath);
    QString suffix = fi.suffix().toLower();
    return suffix == "md" || suffix == "markdown" || suffix == "mdown" ||
           suffix == "mdwn" || suffix == "mkd" || suffix == "mkdn";
}

void TextEditorWindow::toggleView()
{
    if (!m_isMarkdown || !m_renderedView) return;

    m_showRendered = !m_showRendered;

    if (m_showRendered) {
        // Render Markdown
        QString mdText = m_textEdit->toPlainText();
        QString html = MarkdownRenderer::toHtml(mdText);
        m_renderedView->setHtml(html);
        m_stack->setCurrentWidget(m_renderedView);
        m_toggleViewAction->setText(tr("Toggle &Raw/Rendered View (Ctrl+R)"));
    } else {
        m_stack->setCurrentWidget(m_textEdit);
        m_toggleViewAction->setText(tr("Toggle &Raw/Rendered View (Ctrl+R)"));
    }
}

void TextEditorWindow::saveFile()
{
    if (m_binary || m_largeFile)
        return;

    // Encode with the encoding the document was loaded with, so opening a
    // GB18030 file and saving keeps it GB18030 instead of silently
    // converting it to UTF-8.
    const QString codecName = (m_encoding == QLatin1String("UTF-8-BOM"))
                                  ? QStringLiteral("UTF-8") : m_encoding;
    QStringEncoder encoder(codecName.toUtf8().constData(), QStringConverter::Flag::Stateless);
    if (!encoder.isValid()) {
        QMessageBox::critical(this, tr("Save Error"),
                              tr("Unsupported encoding: %1").arg(m_encoding));
        return;
    }

    QByteArray out = encoder(m_textEdit->toPlainText());
    if (encoder.hasError()) {
        QMessageBox::warning(this, tr("Save Error"),
                             tr("The document contains characters that cannot be represented "
                                "in %1.\nPick a different encoding (e.g. UTF-8) from the "
                                "Encoding menu first.")
                                 .arg(encodingDisplayName(m_encoding)));
        return;
    }
    if (!m_bom.isEmpty())
        out.prepend(m_bom);

    QFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::critical(this, tr("Save Error"),
                              tr("Cannot write to file:\n%1").arg(file.errorString()));
        return;
    }
    const qint64 written = file.write(out);
    file.close();
    if (written != out.size()) {
        QMessageBox::critical(this, tr("Save Error"),
                              tr("Failed to write the file:\n%1").arg(file.errorString()));
        return;
    }

    m_textEdit->document()->setModified(false);
    statusBar()->showMessage(tr("Saved"), 3000);
}

void TextEditorWindow::saveFileAs()
{
    if (m_largeFile)
        return;

    QString path = QFileDialog::getSaveFileName(this, tr("Save As"), m_filePath);
    if (path.isEmpty())
        return;

    m_filePath = path;
    QFileInfo fi(path);
    setWindowTitle(fi.fileName() + QStringLiteral(" - Total Commander Editor"));
    saveFile();
}

// ---------------------------------------------------------------------------
// Find
// ---------------------------------------------------------------------------

void TextEditorWindow::findText()
{
    if (m_largeFile && m_largeViewer) {
        // For large files, use a simple input dialog
        bool ok;
        QString text = InputDialog::getText(tr("Find"), tr("Find:"),
                                            QString(), &ok, this);
        if (ok && !text.isEmpty()) {
            m_largeViewer->findText(text);
        }
        return;
    }

    // For small text files: in-line find bar
    if (!m_findBar) {
        m_findBar = new QLineEdit(this);
        m_findBar->setPlaceholderText(tr("Find..."));
        m_findBar->setClearButtonEnabled(true);
        m_findBar->setMaximumHeight(28);

        QWidget *central = centralWidget();
        QVBoxLayout *layout = qobject_cast<QVBoxLayout *>(central->layout());
        if (layout)
            layout->addWidget(m_findBar);

        // Esc closes the find bar and returns focus to the editor
        connect(m_findBar, &QLineEdit::returnPressed, this, [this]() {
            QString text = m_findBar->text();
            if (text.isEmpty()) return;

            QTextCursor cursor = m_textEdit->textCursor();
            bool found = m_textEdit->find(text);

            if (!found) {
                cursor.movePosition(QTextCursor::Start);
                m_textEdit->setTextCursor(cursor);
                found = m_textEdit->find(text);
            }

            if (!found)
                statusBar()->showMessage(tr("Not found: \"%1\"").arg(text), 3000);
        });

        // F3 / Shift+F3 / Ctrl+F inside the find bar: next / previous / again
        m_findNextAction = new QAction(m_findBar);
        m_findNextAction->setShortcut(QKeySequence(Qt::Key_F3));
        m_findNextAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        connect(m_findNextAction, &QAction::triggered, this, [this]() {
            QString text = m_findBar->text();
            if (!text.isEmpty() && !m_textEdit->find(text))
                statusBar()->showMessage(tr("Not found: \"%1\"").arg(text), 3000);
        });
        m_findBar->addAction(m_findNextAction);

        m_findPrevAction = new QAction(m_findBar);
        m_findPrevAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3));
        m_findPrevAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        connect(m_findPrevAction, &QAction::triggered, this, [this]() {
            QString text = m_findBar->text();
            if (!text.isEmpty() && !m_textEdit->find(text, QTextDocument::FindBackward))
                statusBar()->showMessage(tr("Not found: \"%1\"").arg(text), 3000);
        });
        m_findBar->addAction(m_findPrevAction);

        m_findEscAction = new QAction(m_findBar);
        m_findEscAction->setShortcut(QKeySequence(Qt::Key_Escape));
        m_findEscAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        connect(m_findEscAction, &QAction::triggered, this, [this]() {
            m_findBar->hide();
            m_textEdit->setFocus();
        });
        m_findBar->addAction(m_findEscAction);

        connect(m_findBar, &QLineEdit::textChanged, this, [this]() {
            QString text = m_findBar->text();
            if (text.isEmpty()) {
                m_textEdit->moveCursor(QTextCursor::Start);
                m_textEdit->find(QString());
                return;
            }
            m_textEdit->moveCursor(QTextCursor::Start);
            m_textEdit->find(text);
        });

        m_findBar->setFocus();
    } else {
        m_findBar->setVisible(!m_findBar->isVisible());
        if (m_findBar->isVisible())
            m_findBar->setFocus();
    }
}

void TextEditorWindow::goToLine()
{
    bool ok;
    int line = InputDialog::getInt(tr("Go to Line"), tr("Line number:"),
                                  1, 1, 9999999, 1, &ok, this);
    if (!ok) return;

    if (m_largeFile && m_largeViewer) {
        m_largeViewer->goToLine(line);
    } else {
        QTextCursor cursor(m_textEdit->document()->findBlockByNumber(line - 1));
        m_textEdit->setTextCursor(cursor);
        m_textEdit->centerCursor();
    }
}

// ---------------------------------------------------------------------------
// Callbacks from LargeFileViewer
// ---------------------------------------------------------------------------

void TextEditorWindow::onEditorCursorChanged(int line, int col)
{
    if (m_largeViewer) {
        m_statusLabel->setText(tr("Line: %1, Col: %2 | %3 lines | %4 bytes")
                                   .arg(line).arg(col)
                                   .arg(m_largeViewer->lineCount())
                                   .arg(m_fileSize));
    }
}

void TextEditorWindow::onFindResult(const QString &status)
{
    statusBar()->showMessage(status, 3000);
}
