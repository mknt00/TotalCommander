#include "diffdialog.h"
#include "fontmanager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QLineEdit>
#include <QLabel>
#include <QRegularExpression>
#include <QTextEdit>

DiffDialog::DiffDialog(const QString &leftFile, const QString &rightFile, QWidget *parent)
    : QDialog(parent), m_leftFile(leftFile), m_rightFile(rightFile)
{
    setWindowTitle(tr("File Compare"));
    setMinimumSize(900, 600);
    setupUI();
    loadAndCompare();
}

void DiffDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *fileLayout = new QHBoxLayout;
    QLineEdit *leftPath = new QLineEdit(m_leftFile);
    leftPath->setReadOnly(true);
    QPushButton *leftBrowse = new QPushButton(tr("Browse"));
    fileLayout->addWidget(new QLabel(tr("Left:")));
    fileLayout->addWidget(leftPath);
    fileLayout->addWidget(leftBrowse);

    QLineEdit *rightPath = new QLineEdit(m_rightFile);
    rightPath->setReadOnly(true);
    QPushButton *rightBrowse = new QPushButton(tr("Browse"));
    fileLayout->addWidget(new QLabel(tr("Right:")));
    fileLayout->addWidget(rightPath);
    fileLayout->addWidget(rightBrowse);
    mainLayout->addLayout(fileLayout);

    QHBoxLayout *editLayout = new QHBoxLayout;
    m_leftEdit = new QPlainTextEdit;
    m_leftEdit->setReadOnly(true);
    m_leftEdit->setFont(FontManager::monospaceFont());
    m_rightEdit = new QPlainTextEdit;
    m_rightEdit->setReadOnly(true);
    m_rightEdit->setFont(FontManager::monospaceFont());
    editLayout->addWidget(m_leftEdit);
    editLayout->addWidget(m_rightEdit);
    mainLayout->addLayout(editLayout);

    m_statusLabel = new QLabel;
    mainLayout->addWidget(m_statusLabel);

    connect(leftBrowse, &QPushButton::clicked, [=]() {
        QString f = QFileDialog::getOpenFileName(this, tr("Select Left File"));
        if (!f.isEmpty()) { m_leftFile = f; leftPath->setText(f); loadAndCompare(); }
    });
    connect(rightBrowse, &QPushButton::clicked, [=]() {
        QString f = QFileDialog::getOpenFileName(this, tr("Select Right File"));
        if (!f.isEmpty()) { m_rightFile = f; rightPath->setText(f); loadAndCompare(); }
    });
}

void DiffDialog::loadAndCompare()
{
    QFile lf(m_leftFile), rf(m_rightFile);
    QString leftContent, rightContent;

    if (lf.open(QIODevice::ReadOnly))
        leftContent = QString::fromUtf8(lf.readAll());
    if (rf.open(QIODevice::ReadOnly))
        rightContent = QString::fromUtf8(rf.readAll());

    QStringList leftLines = leftContent.split('\n');
    QStringList rightLines = rightContent.split('\n');
    int maxLines = qMax(leftLines.size(), rightLines.size());
    int diffs = 0;

    // Collect output lines first, then join once (much faster than += on strings)
    QStringList leftOut, rightOut;
    leftOut.reserve(maxLines);
    rightOut.reserve(maxLines);

    for (int i = 0; i < maxLines; i++) {
        QString ll = i < leftLines.size() ? leftLines[i] : "";
        QString rl = i < rightLines.size() ? rightLines[i] : "";
        if (ll != rl) {
            leftOut << QString("<<%1>>").arg(ll);
            rightOut << QString("<<%1>>").arg(rl);
            diffs++;
        } else {
            leftOut << ll;
            rightOut << rl;
        }
    }

    m_leftEdit->setPlainText(leftOut.join('\n'));
    m_rightEdit->setPlainText(rightOut.join('\n'));
    m_statusLabel->setText(tr("%1 differences found in %2 lines.").arg(diffs).arg(maxLines));

    // Highlight differences - simple approach: color lines with <<
    // Skip the highlight pass on very large files; it is pure cosmetics.
    if (maxLines <= 50000) {
        QRegularExpression re("<<.*>>");
        QTextCharFormat fmt;
        fmt.setBackground(QColor(255, 220, 220));
        for (auto *edit : {m_leftEdit, m_rightEdit}) {
            QTextCursor c(edit->document());
            while (!c.isNull()) {
                c = edit->document()->find(re, c);
                if (c.isNull()) break;
                c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                c.mergeCharFormat(fmt);
            }
        }
    }
}
