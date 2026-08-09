#include "checksumdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QLineEdit>
#include <QFileInfo>
#include <QApplication>
#include <QProgressDialog>

ChecksumDialog::ChecksumDialog(const QStringList &files, QWidget *parent)
    : QDialog(parent), m_files(files)
{
    setWindowTitle(tr("File Checksums"));
    setMinimumSize(600, 300);
    setupUI();
}

void ChecksumDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *algoLayout = new QHBoxLayout;
    algoLayout->addWidget(new QLabel(tr("Algorithm:")));
    m_algoCombo = new QComboBox;
    m_algoCombo->addItems({"MD5", "SHA-1", "SHA-256", "SHA-512"});
    algoLayout->addWidget(m_algoCombo);
    QPushButton *calcBtn = new QPushButton(tr("Calculate"));
    algoLayout->addWidget(calcBtn);
    algoLayout->addStretch();
    mainLayout->addLayout(algoLayout);

    m_table = new QTableWidget(0, 3);
    m_table->setHorizontalHeaderLabels({tr("File"), tr("Checksum"), tr("Status")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    mainLayout->addWidget(m_table);

    QHBoxLayout *verifyLayout = new QHBoxLayout;
    verifyLayout->addWidget(new QLabel(tr("Verify:")));
    m_verifyInput = new QLineEdit;
    m_verifyInput->setPlaceholderText(tr("Paste expected hash here"));
    verifyLayout->addWidget(m_verifyInput);
    QPushButton *verifyBtn = new QPushButton(tr("Verify"));
    verifyLayout->addWidget(verifyBtn);
    mainLayout->addLayout(verifyLayout);

    m_statusLabel = new QLabel;
    mainLayout->addWidget(m_statusLabel);

    connect(calcBtn, &QPushButton::clicked, this, &ChecksumDialog::calculate);
    connect(verifyBtn, &QPushButton::clicked, this, &ChecksumDialog::verify);
}

void ChecksumDialog::calculate()
{
    m_table->setRowCount(0);
    int algo = m_algoCombo->currentIndex();
    QCryptographicHash::Algorithm hashAlgo;
    switch (algo) {
    case 0: hashAlgo = QCryptographicHash::Md5; break;
    case 1: hashAlgo = QCryptographicHash::Sha1; break;
    case 2: hashAlgo = QCryptographicHash::Sha256; break;
    default: hashAlgo = QCryptographicHash::Sha512; break;
    }

    // Progress dialog for potentially large files
    QProgressDialog progress(tr("Calculating checksums..."), tr("Cancel"), 0, m_files.size(), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);

    for (int i = 0; i < m_files.size(); ++i) {
        if (progress.wasCanceled()) break;
        progress.setValue(i + 1);
        progress.setLabelText(tr("Hashing: %1").arg(QFileInfo(m_files[i]).fileName()));
        QApplication::processEvents();

        QFile file(m_files[i]);
        if (!file.open(QIODevice::ReadOnly)) continue;
        QCryptographicHash hash(hashAlgo);
        // Hash in chunks so large files don't block UI; report progress
        QByteArray buf;
        buf.resize(1024 * 1024);
        qint64 sz = file.size();
        qint64 readTotal = 0;
        while (!file.atEnd()) {
            qint64 n = file.read(buf.data(), buf.size());
            if (n <= 0) break;
            hash.addData(buf.constData(), n);
            readTotal += n;
            if (progress.wasCanceled()) break;
            // Throttle event processing
            if ((readTotal / (1024*1024)) % 8 == 0) {
                QApplication::processEvents();
                if (progress.wasCanceled()) break;
            }
        }
        Q_UNUSED(sz);
        QString checksum = hash.result().toHex();

        int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(QFileInfo(m_files[i]).fileName()));
        m_table->setItem(row, 1, new QTableWidgetItem(checksum));
        m_table->setItem(row, 2, new QTableWidgetItem(tr("OK")));
    }
    progress.close();
    m_statusLabel->setText(tr("Calculated %1 checksums.").arg(m_table->rowCount()));
}

void ChecksumDialog::verify()
{
    QString expected = m_verifyInput->text().trimmed().toLower();
    if (expected.isEmpty()) return;
    for (int i = 0; i < m_table->rowCount(); i++) {
        QString actual = m_table->item(i, 1)->text().toLower();
        if (actual == expected) {
            m_table->item(i, 2)->setText(tr("MATCH"));
            m_table->item(i, 2)->setBackground(QColor(200, 255, 200));
            m_statusLabel->setText(tr("Match found: %1").arg(m_table->item(i, 0)->text()));
            return;
        }
    }
    m_statusLabel->setText(tr("No match found."));
}
