#include "syncdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QLineEdit>
#include <QTreeWidget>
#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QApplication>
#include <QProgressDialog>

SyncDialog::SyncDialog(const QString &leftDir, const QString &rightDir, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Directory Synchronization"));
    setMinimumSize(800, 500);
    resize(900, 600);
    setupUI();
    m_leftDir->setText(leftDir);
    m_rightDir->setText(rightDir);
}

void SyncDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *dirLayout = new QHBoxLayout;
    dirLayout->addWidget(new QLabel(tr("Left:")));
    m_leftDir = new QLineEdit;
    dirLayout->addWidget(m_leftDir);
    dirLayout->addWidget(new QLabel(tr("Right:")));
    m_rightDir = new QLineEdit;
    dirLayout->addWidget(m_rightDir);
    QPushButton *browseL = new QPushButton(tr("Browse"));
    QPushButton *browseR = new QPushButton(tr("Browse"));
    dirLayout->addWidget(browseL);
    dirLayout->addWidget(browseR);
    mainLayout->addLayout(dirLayout);

    QHBoxLayout *optLayout = new QHBoxLayout;
    m_checkNewer = new QCheckBox(tr("Copy only newer files"));
    m_checkContent = new QCheckBox(tr("Compare by content"));
    m_checkNewer->setChecked(true);
    optLayout->addWidget(m_checkNewer);
    optLayout->addWidget(m_checkContent);
    QPushButton *compareBtn = new QPushButton(tr("Compare"));
    optLayout->addWidget(compareBtn);
    optLayout->addStretch();
    mainLayout->addLayout(optLayout);

    m_diffTree = new QTreeWidget;
    m_diffTree->setHeaderLabels({tr("File"), tr("Left"), tr("Right"), tr("Action")});
    m_diffTree->header()->setStretchLastSection(true);
    mainLayout->addWidget(m_diffTree);

    QHBoxLayout *syncLayout = new QHBoxLayout;
    QPushButton *syncLeftBtn = new QPushButton(tr("<< Sync Left"));
    QPushButton *syncRightBtn = new QPushButton(tr("Sync Right >>"));
    QPushButton *syncBothBtn = new QPushButton(tr("Synchronize Both"));
    syncLayout->addWidget(syncLeftBtn);
    syncLayout->addWidget(syncRightBtn);
    syncLayout->addWidget(syncBothBtn);
    syncLayout->addStretch();
    mainLayout->addLayout(syncLayout);

    m_statusLabel = new QLabel(tr("Click Compare to start."));
    mainLayout->addWidget(m_statusLabel);

    connect(compareBtn, &QPushButton::clicked, this, &SyncDialog::compare);
    connect(syncLeftBtn, &QPushButton::clicked, this, &SyncDialog::syncLeft);
    connect(syncRightBtn, &QPushButton::clicked, this, &SyncDialog::syncRight);
    connect(syncBothBtn, &QPushButton::clicked, this, &SyncDialog::syncBoth);
    connect(browseL, &QPushButton::clicked, [=]() {
        QString d = QFileDialog::getExistingDirectory(this, tr("Left Directory"), m_leftDir->text());
        if (!d.isEmpty()) m_leftDir->setText(d);
    });
    connect(browseR, &QPushButton::clicked, [=]() {
        QString d = QFileDialog::getExistingDirectory(this, tr("Right Directory"), m_rightDir->text());
        if (!d.isEmpty()) m_rightDir->setText(d);
    });
}

void SyncDialog::compare()
{
    m_diffTree->clear();
    QString left = m_leftDir->text();
    QString right = m_rightDir->text();
    if (left.isEmpty() || right.isEmpty()) return;

    QDir leftDir(left), rightDir(right);
    QStringList leftFiles = leftDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    QStringList rightFiles = rightDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    QSet<QString> allFiles;
    allFiles.unite(QSet<QString>(leftFiles.begin(), leftFiles.end()));
    allFiles.unite(QSet<QString>(rightFiles.begin(), rightFiles.end()));

    int diffCount = 0;
    for (const QString &name : allFiles) {
        bool inLeft = leftFiles.contains(name);
        bool inRight = rightFiles.contains(name);
        QString leftInfo, rightInfo, action;

        if (inLeft && !inRight) {
            QFileInfo fi(leftDir.filePath(name));
            leftInfo = fi.isDir() ? tr("Dir") : QString::number(fi.size());
            action = tr(">> Copy Right");
            diffCount++;
        } else if (!inLeft && inRight) {
            QFileInfo fi(rightDir.filePath(name));
            rightInfo = fi.isDir() ? tr("Dir") : QString::number(fi.size());
            action = tr("<< Copy Left");
            diffCount++;
        } else {
            QFileInfo lfi(leftDir.filePath(name));
            QFileInfo rfi(rightDir.filePath(name));
            leftInfo = lfi.isDir() ? tr("Dir") : QString::number(lfi.size());
            rightInfo = rfi.isDir() ? tr("Dir") : QString::number(rfi.size());
            if (lfi.isDir() && rfi.isDir()) continue;
            if (m_checkNewer->isChecked() && lfi.lastModified() > rfi.lastModified()) {
                action = tr(">> Newer on Left");
                diffCount++;
            } else if (m_checkNewer->isChecked() && rfi.lastModified() > lfi.lastModified()) {
                action = tr("<< Newer on Right");
                diffCount++;
            } else if (lfi.size() != rfi.size()) {
                action = tr("Different size");
                diffCount++;
            }
        }
        if (!action.isEmpty()) {
            QTreeWidgetItem *item = new QTreeWidgetItem({name, leftInfo, rightInfo, action});
            m_diffTree->addTopLevelItem(item);
        }
    }
    m_statusLabel->setText(tr("%1 differences found.").arg(diffCount));
}

void SyncDialog::syncLeft()
{
    QList<QString> names;
    for (int i = 0; i < m_diffTree->topLevelItemCount(); i++) {
        QTreeWidgetItem *item = m_diffTree->topLevelItem(i);
        if (item->text(3).contains("<<")) names.append(item->text(0));
    }
    if (names.isEmpty()) { QMessageBox::information(this, tr("Sync"), tr("Nothing to sync to left.")); return; }

    QProgressDialog progress(tr("Synchronizing to left..."), tr("Cancel"), 0, names.size(), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(200);
    int copied = 0, failed = 0;
    for (int i = 0; i < names.size(); ++i) {
        if (progress.wasCanceled()) break;
        progress.setValue(i + 1);
        progress.setLabelText(tr("Copying: %1").arg(names[i]));
        QApplication::processEvents();
        if (QFile::copy(m_rightDir->text() + "/" + names[i], m_leftDir->text() + "/" + names[i])) copied++;
        else failed++;
    }
    progress.close();
    if (failed > 0)
        QMessageBox::warning(this, tr("Sync"), tr("Copied %1, failed %2 (check permissions).").arg(copied).arg(failed));
    else
        QMessageBox::information(this, tr("Sync"), tr("Copied %1 files to left.").arg(copied));
    compare();
}

void SyncDialog::syncRight()
{
    QList<QString> names;
    for (int i = 0; i < m_diffTree->topLevelItemCount(); i++) {
        QTreeWidgetItem *item = m_diffTree->topLevelItem(i);
        if (item->text(3).contains(">>")) names.append(item->text(0));
    }
    if (names.isEmpty()) { QMessageBox::information(this, tr("Sync"), tr("Nothing to sync to right.")); return; }

    QProgressDialog progress(tr("Synchronizing to right..."), tr("Cancel"), 0, names.size(), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(200);
    int copied = 0, failed = 0;
    for (int i = 0; i < names.size(); ++i) {
        if (progress.wasCanceled()) break;
        progress.setValue(i + 1);
        progress.setLabelText(tr("Copying: %1").arg(names[i]));
        QApplication::processEvents();
        if (QFile::copy(m_leftDir->text() + "/" + names[i], m_rightDir->text() + "/" + names[i])) copied++;
        else failed++;
    }
    progress.close();
    if (failed > 0)
        QMessageBox::warning(this, tr("Sync"), tr("Copied %1, failed %2 (check permissions).").arg(copied).arg(failed));
    else
        QMessageBox::information(this, tr("Sync"), tr("Copied %1 files to right.").arg(copied));
    compare();
}

void SyncDialog::syncBoth()
{
    syncLeft();
    syncRight();
}
