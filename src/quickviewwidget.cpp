#include "quickviewwidget.h"
#include "largefileviewer.h"
#include "markdownrenderer.h"

#include <QStackedWidget>
#include <QLabel>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QKeyEvent>

namespace {
constexpr qint64 MD_CAP = 5LL * 1024 * 1024;   // rendered Markdown cap
bool isImageFile(const QString &path)
{
    static const QStringList exts = {
        "png", "jpg", "jpeg", "gif", "bmp", "svg", "webp", "xpm", "ico"
    };
    return exts.contains(QFileInfo(path).suffix().toLower());
}
bool isMarkdownFile(const QString &path)
{
    static const QStringList exts = {"md", "markdown"};
    return exts.contains(QFileInfo(path).suffix().toLower());
}
bool looksBinary(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray head = f.read(4096);
    int nulls = 0;
    for (char c : head) {
        if (c == '\0' && ++nulls >= 2) return true;
    }
    return false;
}
}

QuickViewWidget::QuickViewWidget(const QString &filePath, QWidget *parent)
    : QWidget(parent)
    , m_filePath(filePath)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    QLabel *title = new QLabel(QFileInfo(filePath).fileName());
    title->setObjectName(QStringLiteral("quickViewTitle"));
    layout->addWidget(title);

    m_stack = new QStackedWidget(this);
    layout->addWidget(m_stack, 1);
    buildView();
}

void QuickViewWidget::buildView()
{
    const QFileInfo fi(m_filePath);
    if (!fi.isFile() || fi.size() == 0) {
        m_mode = Empty;
        QLabel *empty = new QLabel(tr("No file to preview."));
        empty->setAlignment(Qt::AlignCenter);
        m_stack->addWidget(empty);
        m_stack->setCurrentWidget(empty);
        return;
    }

    if (isImageFile(m_filePath)) {
        QImageReader reader(m_filePath);
        const QImage img = reader.read();
        if (!img.isNull()) {
            m_mode = Image;
            m_imageLabel = new QLabel;
            m_imageLabel->setAlignment(Qt::AlignCenter);
            m_imageLabel->setPixmap(QPixmap::fromImage(img));
            m_imageLabel->setScaledContents(false);
            m_imageLabel->setBackgroundRole(QPalette::Dark);
            m_imageLabel->setAutoFillBackground(true);
            m_stack->addWidget(m_imageLabel);
            m_stack->setCurrentWidget(m_imageLabel);
            return;
        }
        // Not actually a decodable image — fall through to text/hex.
    }

    if (isMarkdownFile(m_filePath) && fi.size() <= MD_CAP) {
        QFile f(m_filePath);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            m_mode = Markdown;
            m_mdView = new QTextEdit;
            m_mdView->setReadOnly(true);
            m_mdView->setHtml(MarkdownRenderer::toHtml(
                QString::fromUtf8(f.readAll())));
            m_stack->addWidget(m_mdView);
            m_stack->setCurrentWidget(m_mdView);
            return;
        }
    }

    if (looksBinary(m_filePath)) {
        m_mode = Hex;
        m_viewer = new LargeFileViewer(m_filePath, LargeFileViewer::HexMode, this);
    } else {
        // Virtualized view: handles anything from tiny to multi-GB text.
        m_mode = Text;
        m_viewer = new LargeFileViewer(m_filePath, LargeFileViewer::TextMode, this);
    }
    m_stack->addWidget(m_viewer);
    m_stack->setCurrentWidget(m_viewer);
    m_viewer->setFocus();
}

void QuickViewWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_F3) {
        emit closeRequested();
        return;
    }
    QWidget::keyPressEvent(event);
}
