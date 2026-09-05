#include "extractdialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QCheckBox>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QLocale>
#include <QFileIconProvider>
#include <QIcon>
#include <QPixmap>

static QString humanSize(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes);
}

ExtractDialog::ExtractDialog(const QString &archivePath,
                             const QString &defaultDir,
                             QWidget *parent)
    : QDialog(parent), m_archivePath(archivePath)
{
    QFileInfo fi(archivePath);

    setWindowTitle(tr("Extract Archive"));
    setMinimumSize(480, 260);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setWindowModality(Qt::WindowModal);

    // Header with archive icon + name
    auto *iconLabel = new QLabel;
    iconLabel->setPixmap(QFileIconProvider().icon(fi).pixmap(32, 32));
    iconLabel->setFixedSize(36, 36);

    auto *titleLabel = new QLabel(tr("Extract archive"));
    QFont f = titleLabel->font();
    f.setBold(true);
    f.setPointSize(f.pointSize() + 1);
    titleLabel->setFont(f);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(10);
    headerLayout->addWidget(iconLabel);
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();

    auto *infoLabel = new QLabel(
        tr("Archive: %1\nSize: %2").arg(fi.fileName()).arg(humanSize(fi.size())));
    infoLabel->setWordWrap(true);

    // Destination folder
    auto *destLabel = new QLabel(tr("Destination folder:"));
    m_destEdit = new QLineEdit(defaultDir);
    auto *browseBtn = new QPushButton(tr("Browse..."));
    connect(browseBtn, &QPushButton::clicked, this, &ExtractDialog::browse);

    auto *destLayout = new QHBoxLayout;
    destLayout->addWidget(m_destEdit);
    destLayout->addWidget(browseBtn);

    // Options
    m_subfolderCheck = new QCheckBox(tr("Extract into a subfolder named after the archive"));
    m_subfolderCheck->setChecked(true);
    m_overwriteCheck = new QCheckBox(tr("Overwrite existing files"));
    connect(m_subfolderCheck, &QCheckBox::toggled, this, &ExtractDialog::updateUi);

    // Preview of effective target
    m_previewLabel = new QLabel;
    m_previewLabel->setWordWrap(true);
    QFont pf = m_previewLabel->font();
    pf.setItalic(true);
    m_previewLabel->setFont(pf);

    // Buttons
    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_buttonBox = buttonBox;
    buttonBox->button(QDialogButtonBox::Ok)->setDefault(true);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->addLayout(headerLayout);
    mainLayout->addWidget(infoLabel);
    mainLayout->addWidget(destLabel);
    mainLayout->addLayout(destLayout);
    mainLayout->addWidget(m_subfolderCheck);
    mainLayout->addWidget(m_overwriteCheck);
    mainLayout->addWidget(m_previewLabel);
    mainLayout->addWidget(buttonBox);

    updateUi();
}

void ExtractDialog::browse()
{
    QString dir = QFileDialog::getExistingDirectory(
        this, tr("Select destination folder"), m_destEdit->text());
    if (!dir.isEmpty()) {
        m_destEdit->setText(dir);
        updateUi();
    }
}

void ExtractDialog::updateUi()
{
    QString base = m_destEdit->text().trimmed();
    bool valid = !base.isEmpty();
    m_buttonBox->button(QDialogButtonBox::Ok)->setEnabled(valid);

    QString effective = base;
    QString shown = base;
    if (m_subfolderCheck->isChecked()) {
        QString sub = QFileInfo(m_archivePath).completeBaseName();
        effective = QDir(base).filePath(sub);
        shown = effective;
    }
    m_previewLabel->setText(tr("Files will be extracted to: %1").arg(shown));
}

QString ExtractDialog::destinationDir() const
{
    QString base = m_destEdit->text().trimmed();
    if (m_subfolderCheck->isChecked()) {
        return QDir(base).filePath(QFileInfo(m_archivePath).completeBaseName());
    }
    return base;
}

bool ExtractDialog::extractToSubfolder() const
{
    return m_subfolderCheck->isChecked();
}

bool ExtractDialog::overwrite() const
{
    return m_overwriteCheck->isChecked();
}
