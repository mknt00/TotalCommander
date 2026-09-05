#include "createdirdialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QFileIconProvider>
#include <QIcon>
#include <QPixmap>
#include <QDir>

CreateDirDialog::CreateDirDialog(const QString &baseDir, QWidget *parent)
    : QDialog(parent)
{
    m_baseDir = baseDir;

    setWindowTitle(tr("Create Directory"));
    setMinimumSize(440, 200);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setWindowModality(Qt::WindowModal);

    auto *iconLabel = new QLabel;
    iconLabel->setPixmap(QFileIconProvider()
                             .icon(QFileIconProvider::Folder)
                             .pixmap(32, 32));
    iconLabel->setFixedSize(36, 36);

    auto *titleLabel = new QLabel(tr("Create new folder"));
    QFont f = titleLabel->font();
    f.setBold(true);
    f.setPointSize(f.pointSize() + 1);
    titleLabel->setFont(f);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(10);
    headerLayout->addWidget(iconLabel);
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();

    auto *baseLabel = new QLabel(tr("In folder:"));
    auto *baseEdit = new QLineEdit(baseDir);
    baseEdit->setReadOnly(true);
    baseEdit->setObjectName("readonly");

    auto *nameLabel = new QLabel(tr("Folder name:"));
    m_nameEdit = new QLineEdit;
    connect(m_nameEdit, &QLineEdit::textChanged, this, &CreateDirDialog::updatePreview);

    m_previewLabel = new QLabel;
    m_previewLabel->setWordWrap(true);
    QFont pf = m_previewLabel->font();
    pf.setItalic(true);
    m_previewLabel->setFont(pf);

    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_okBtn = buttonBox->button(QDialogButtonBox::Ok);
    m_okBtn->setDefault(true);
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->addLayout(headerLayout);
    mainLayout->addWidget(baseLabel);
    mainLayout->addWidget(baseEdit);
    mainLayout->addWidget(nameLabel);
    mainLayout->addWidget(m_nameEdit);
    mainLayout->addWidget(m_previewLabel);
    mainLayout->addWidget(buttonBox);

    updatePreview();
    m_nameEdit->setFocus();
}

QString CreateDirDialog::dirName() const
{
    return m_nameEdit->text().trimmed();
}

void CreateDirDialog::updatePreview()
{
    QString name = dirName();
    m_okBtn->setEnabled(!name.isEmpty());
    QString full = QDir(m_baseDir).filePath(name);
    m_previewLabel->setText(tr("Will create: %1").arg(full));
}
