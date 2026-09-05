#include "batchrenamedialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileInfo>
#include <QSet>

BatchRenameDialog::BatchRenameDialog(const QStringList &files, QWidget *parent)
    : QDialog(parent), m_files(files)
{
    setWindowTitle(tr("Batch Rename"));
    setMinimumSize(600, 400);
    setupUI();
}

void BatchRenameDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *modeLayout = new QHBoxLayout;
    modeLayout->addWidget(new QLabel(tr("Mode:")));
    m_modeCombo = new QComboBox;
    m_modeCombo->addItems({tr("Find && Replace"), tr("Add Prefix"), tr("Add Suffix"),
                           tr("Number Sequence"), tr("Change Extension"), tr("Case Change")});
    modeLayout->addWidget(m_modeCombo);
    mainLayout->addLayout(modeLayout);

    QHBoxLayout *patternLayout = new QHBoxLayout;
    patternLayout->addWidget(new QLabel(tr("Find:")));
    m_pattern = new QLineEdit;
    patternLayout->addWidget(m_pattern);
    patternLayout->addWidget(new QLabel(tr("Replace:")));
    m_replace = new QLineEdit;
    patternLayout->addWidget(m_replace);
    mainLayout->addLayout(patternLayout);

    QHBoxLayout *seqLayout = new QHBoxLayout;
    seqLayout->addWidget(new QLabel(tr("Start #: ")));
    m_startNum = new QLineEdit("1");
    m_startNum->setMaximumWidth(60);
    seqLayout->addWidget(m_startNum);
    seqLayout->addStretch();
    mainLayout->addLayout(seqLayout);

    QHBoxLayout *btnLayout = new QHBoxLayout;
    QPushButton *previewBtn = new QPushButton(tr("Preview"));
    QPushButton *applyBtn = new QPushButton(tr("Apply"));
    btnLayout->addWidget(previewBtn);
    btnLayout->addWidget(applyBtn);
    btnLayout->addStretch();
    mainLayout->addLayout(btnLayout);

    m_table = new QTableWidget(0, 2);
    m_table->setHorizontalHeaderLabels({tr("Original"), tr("New Name")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    mainLayout->addWidget(m_table);

    m_previewLabel = new QLabel;
    mainLayout->addWidget(m_previewLabel);

    connect(m_modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &BatchRenameDialog::preview);
    connect(previewBtn, &QPushButton::clicked, this, &BatchRenameDialog::preview);
    connect(applyBtn, &QPushButton::clicked, this, &BatchRenameDialog::apply);
}

void BatchRenameDialog::preview()
{
    m_table->setRowCount(0);
    int mode = m_modeCombo->currentIndex();
    int counter = m_startNum->text().toInt();
    QString find = m_pattern->text();
    QString repl = m_replace->text();

    for (const QString &filePath : m_files) {
        QFileInfo fi(filePath);
        QString name = fi.fileName();
        QString newName;

        switch (mode) {
        case 0: // Find & Replace
            newName = name;
            newName.replace(find, repl);
            break;
        case 1: // Prefix
            newName = repl + name;
            break;
        case 2: // Suffix
            newName = fi.completeBaseName() + repl + "." + fi.suffix();
            break;
        case 3: // Number
            newName = QString("%1_%2.%3").arg(repl).arg(counter++, 3, 10, QChar('0')).arg(fi.suffix());
            break;
        case 4: // Extension
            newName = fi.completeBaseName() + "." + repl;
            break;
        case 5: // Case
            newName = name.toUpper();
            break;
        }

        int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(name));
        m_table->setItem(row, 1, new QTableWidgetItem(newName));
    }
    m_previewLabel->setText(tr("%1 files to rename.").arg(m_table->rowCount()));
}

void BatchRenameDialog::apply()
{
    // Detect collisions up front: two items renamed to the same name, or a
    // rename onto an existing unrelated file, would silently lose data.
    QSet<QString> targets;
    QStringList errors;
    for (int i = 0; i < m_table->rowCount(); i++) {
        QString orig = m_table->item(i, 0)->text();
        QString newName = m_table->item(i, 1)->text();
        if (orig == newName) continue;
        if (targets.contains(newName.toLower())) {
            errors << tr("Multiple items would be named \"%1\".").arg(newName);
            continue;
        }
        targets.insert(newName.toLower());
        QString destPath = QFileInfo(m_files[i]).absolutePath() + "/" + newName;
        bool caseOnlyRename = (orig.compare(newName, Qt::CaseInsensitive) == 0);
        if (QFileInfo::exists(destPath) && !caseOnlyRename) {
            // A case-only rename onto itself is fine; any other existing
            // file must not be clobbered.
            errors << tr("\"%1\" already exists.").arg(newName);
        }
    }
    if (!errors.isEmpty()) {
        QMessageBox::warning(this, tr("Rename"),
                             tr("Cannot apply:\n") + errors.join('\n'));
        return;
    }

    int renamed = 0;
    QStringList failures;
    for (int i = 0; i < m_table->rowCount(); i++) {
        QString orig = m_table->item(i, 0)->text();
        QString newName = m_table->item(i, 1)->text();
        if (orig == newName) continue;
        if (QFile::rename(m_files[i], QFileInfo(m_files[i]).absolutePath() + "/" + newName)) {
            renamed++;
        } else {
            failures << tr("- %1").arg(orig);
        }
    }
    if (failures.isEmpty()) {
        QMessageBox::information(this, tr("Rename"), tr("Renamed %1 files.").arg(renamed));
    } else {
        QMessageBox::warning(this, tr("Operation incomplete"),
            tr("Renamed %1 file(s); could not rename:\n").arg(renamed)
                + failures.join('\n').left(2000));
    }
    accept();
}
