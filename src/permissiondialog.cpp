#include "permissiondialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QMessageBox>

PermissionDialog::PermissionDialog(const QString &filePath, QWidget *parent)
    : QDialog(parent), m_filePath(filePath)
{
    setWindowTitle(tr("Permissions"));
    setMinimumSize(400, 300);
    setupUI();
    loadPermissions();
}

void PermissionDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *fileLayout = new QHBoxLayout;
    fileLayout->addWidget(new QLabel(tr("File:")));
    QLineEdit *fileEdit = new QLineEdit(m_filePath);
    fileEdit->setReadOnly(true);
    fileLayout->addWidget(fileEdit);
    mainLayout->addLayout(fileLayout);

    // Permission grid
    QGridLayout *grid = new QGridLayout;
    grid->addWidget(new QLabel(""), 0, 0);
    grid->addWidget(new QLabel(tr("Read")), 0, 1);
    grid->addWidget(new QLabel(tr("Write")), 0, 2);
    grid->addWidget(new QLabel(tr("Execute")), 0, 3);

    grid->addWidget(new QLabel(tr("Owner:")), 1, 0);
    m_ownerRead = new QCheckBox; m_ownerWrite = new QCheckBox; m_ownerExec = new QCheckBox;
    grid->addWidget(m_ownerRead, 1, 1); grid->addWidget(m_ownerWrite, 1, 2); grid->addWidget(m_ownerExec, 1, 3);

    grid->addWidget(new QLabel(tr("Group:")), 2, 0);
    m_groupRead = new QCheckBox; m_groupWrite = new QCheckBox; m_groupExec = new QCheckBox;
    grid->addWidget(m_groupRead, 2, 1); grid->addWidget(m_groupWrite, 2, 2); grid->addWidget(m_groupExec, 2, 3);

    grid->addWidget(new QLabel(tr("Other:")), 3, 0);
    m_otherRead = new QCheckBox; m_otherWrite = new QCheckBox; m_otherExec = new QCheckBox;
    grid->addWidget(m_otherRead, 3, 1); grid->addWidget(m_otherWrite, 3, 2); grid->addWidget(m_otherExec, 3, 3);

    grid->addWidget(new QLabel(tr("Special:")), 4, 0);
    m_setuid = new QCheckBox(tr("SetUID")); m_setgid = new QCheckBox(tr("SetGID")); m_sticky = new QCheckBox(tr("Sticky"));
    grid->addWidget(m_setuid, 4, 1); grid->addWidget(m_setgid, 4, 2); grid->addWidget(m_sticky, 4, 3);

    mainLayout->addLayout(grid);

    QHBoxLayout *octalLayout = new QHBoxLayout;
    octalLayout->addWidget(new QLabel(tr("Octal:")));
    m_octalEdit = new QLineEdit("644");
    m_octalEdit->setMaximumWidth(60);
    octalLayout->addWidget(m_octalEdit);
    octalLayout->addStretch();
    mainLayout->addLayout(octalLayout);

    QHBoxLayout *ownerLayout = new QHBoxLayout;
    ownerLayout->addWidget(new QLabel(tr("Owner:")));
    m_ownerEdit = new QLineEdit;
    ownerLayout->addWidget(m_ownerEdit);
    ownerLayout->addWidget(new QLabel(tr("Group:")));
    m_groupEdit = new QLineEdit;
    ownerLayout->addWidget(m_groupEdit);
    mainLayout->addLayout(ownerLayout);

    QHBoxLayout *btnLayout = new QHBoxLayout;
    QPushButton *applyBtn = new QPushButton(tr("Apply"));
    btnLayout->addWidget(applyBtn);
    btnLayout->addStretch();
    mainLayout->addLayout(btnLayout);

    connect(applyBtn, &QPushButton::clicked, this, &PermissionDialog::apply);
    auto updateOctalSlot = [=]() { updateOctal(); };
    connect(m_ownerRead, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_ownerWrite, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_ownerExec, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_groupRead, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_groupWrite, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_groupExec, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_otherRead, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_otherWrite, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_otherExec, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_setuid, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_setgid, &QCheckBox::clicked, this, updateOctalSlot);
    connect(m_sticky, &QCheckBox::clicked, this, updateOctalSlot);
}

void PermissionDialog::loadPermissions()
{
    QFileInfo fi(m_filePath);
    QFile::Permissions perm = fi.permissions();

    m_ownerRead->setChecked(perm & QFileDevice::ReadOwner);
    m_ownerWrite->setChecked(perm & QFileDevice::WriteOwner);
    m_ownerExec->setChecked(perm & QFileDevice::ExeOwner);
    m_groupRead->setChecked(perm & QFileDevice::ReadGroup);
    m_groupWrite->setChecked(perm & QFileDevice::WriteGroup);
    m_groupExec->setChecked(perm & QFileDevice::ExeGroup);
    m_otherRead->setChecked(perm & QFileDevice::ReadOther);
    m_otherWrite->setChecked(perm & QFileDevice::WriteOther);
    m_otherExec->setChecked(perm & QFileDevice::ExeOther);

    m_ownerEdit->setText(fi.owner());
    m_groupEdit->setText(fi.group());
    updateOctal();
}

void PermissionDialog::updateOctal()
{
    int owner = (m_ownerRead->isChecked() ? 4 : 0) + (m_ownerWrite->isChecked() ? 2 : 0) + (m_ownerExec->isChecked() ? 1 : 0);
    int group = (m_groupRead->isChecked() ? 4 : 0) + (m_groupWrite->isChecked() ? 2 : 0) + (m_groupExec->isChecked() ? 1 : 0);
    int other = (m_otherRead->isChecked() ? 4 : 0) + (m_otherWrite->isChecked() ? 2 : 0) + (m_otherExec->isChecked() ? 1 : 0);
    int special = (m_setuid->isChecked() ? 4 : 0) + (m_setgid->isChecked() ? 2 : 0) + (m_sticky->isChecked() ? 1 : 0);
    m_octalEdit->setText(QString("%1%2%3%4").arg(special).arg(owner).arg(group).arg(other));
}

void PermissionDialog::apply()
{
    // Map the checkboxes straight to QFile permissions — no chmod subprocess,
    // no GUI freeze, and errors are reported precisely.
    QFile::Permissions perm;
    if (m_ownerRead->isChecked())  perm |= QFileDevice::ReadOwner;
    if (m_ownerWrite->isChecked()) perm |= QFileDevice::WriteOwner;
    if (m_ownerExec->isChecked())  perm |= QFileDevice::ExeOwner;
    if (m_groupRead->isChecked())  perm |= QFileDevice::ReadGroup;
    if (m_groupWrite->isChecked()) perm |= QFileDevice::WriteGroup;
    if (m_groupExec->isChecked())  perm |= QFileDevice::ExeGroup;
    if (m_otherRead->isChecked())  perm |= QFileDevice::ReadOther;
    if (m_otherWrite->isChecked()) perm |= QFileDevice::WriteOther;
    if (m_otherExec->isChecked())  perm |= QFileDevice::ExeOther;

    QFile file(m_filePath);
    bool chmodOk = file.setPermissions(perm);
    if (!chmodOk)
        chmodOk = file.permissions() == perm;  // e.g. the mode already matched

    bool wantChown = !m_ownerEdit->text().isEmpty() && !m_groupEdit->text().isEmpty();
    bool chownOk = true;
    if (wantChown) {
        // Ownership changes require a subprocess (root); synchronous use is
        // acceptable here — the command returns quickly.
        int chownResult = QProcess::execute("chown",
            QStringList() << m_ownerEdit->text() + ":" + m_groupEdit->text() << m_filePath);
        chownOk = (chownResult == 0);
    }

    if (chmodOk && chownOk) {
        QMessageBox::information(this, tr("Permissions"), tr("Permissions applied."));
        accept();
    } else {
        QString errors;
        if (!chmodOk)
            errors += tr("\n- chmod failed (permission denied? Run with sudo or check ownership).");
        if (wantChown && !chownOk)
            errors += tr("\n- chown failed (only root can change ownership).");
        QMessageBox::warning(this, tr("Permissions"), tr("Failed to apply permissions:%1").arg(errors));
    }
}
