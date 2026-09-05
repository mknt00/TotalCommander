#include "renamedialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFileIconProvider>
#include <QIcon>
#include <QPixmap>

RenameDialog::RenameDialog(const QString &oldPath, QWidget *parent)
    : QDialog(parent)
{
    QFileInfo fi(oldPath);
    m_dir = fi.absolutePath();
    m_oldName = fi.fileName();

    setWindowTitle(tr("Rename"));
    setMinimumSize(460, 220);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setWindowModality(Qt::WindowModal);

    // Header: file icon + title
    auto *iconLabel = new QLabel;
    QIcon icon = QFileIconProvider().icon(fi);
    iconLabel->setPixmap(icon.pixmap(32, 32));
    iconLabel->setFixedSize(36, 36);

    auto *titleLabel = new QLabel(tr("Rename item"));
    QFont f = titleLabel->font();
    f.setBold(true);
    f.setPointSize(f.pointSize() + 1);
    titleLabel->setFont(f);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(10);
    headerLayout->addWidget(iconLabel);
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();

    // Current path (read only)
    auto *pathLabel = new QLabel(tr("Current location:"));
    auto *pathEdit = new QLineEdit(fi.absoluteFilePath());
    pathEdit->setReadOnly(true);
    pathEdit->setObjectName("readonly");

    // New name
    auto *nameLabel = new QLabel(tr("New name:"));
    m_nameEdit = new QLineEdit(fi.fileName());
    m_nameEdit->selectAll();
    connect(m_nameEdit, &QLineEdit::textChanged, this, &RenameDialog::updatePreview);

    // Preview
    m_previewLabel = new QLabel;
    m_previewLabel->setWordWrap(true);
    QFont pf = m_previewLabel->font();
    pf.setItalic(true);
    m_previewLabel->setFont(pf);

    // Buttons
    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_okBtn = buttonBox->button(QDialogButtonBox::Ok);
    m_okBtn->setDefault(true);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->addLayout(headerLayout);
    mainLayout->addWidget(pathLabel);
    mainLayout->addWidget(pathEdit);
    mainLayout->addWidget(nameLabel);
    mainLayout->addWidget(m_nameEdit);
    mainLayout->addWidget(m_previewLabel);
    mainLayout->addWidget(buttonBox);

    updatePreview();
    m_nameEdit->setFocus();
}

QString RenameDialog::newName() const
{
    return m_nameEdit->text().trimmed();
}

void RenameDialog::updatePreview()
{
    QString name = newName();
    bool valid = !name.isEmpty() && name != m_oldName;
    m_okBtn->setEnabled(valid);
    m_previewLabel->setText(tr("New location: %1").arg(m_dir + "/" + name));
}
