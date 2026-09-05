#include "checksumdialog.h"
#include "progressdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QLineEdit>
#include <QFileInfo>
#include <QApplication>
#include <QThread>

// ---------------------------------------------------------------------------
// HashWorker — hashes every file on a background thread.
// Pattern mirrors SearchWorker / DirSizeWorker elsewhere in this codebase.
// ---------------------------------------------------------------------------
class HashWorker : public QObject
{
    Q_OBJECT
public:
    QStringList files;
    QCryptographicHash::Algorithm algo = QCryptographicHash::Md5;
    std::atomic_bool stop{false};

public slots:
    void run()
    {
        for (const QString &path : files) {
            if (stop) break;
            emit oneDone(QFileInfo(path).fileName(), hashFile(path));
        }
        emit finished();
    }

signals:
    void oneDone(const QString &fileName, const QString &checksum);
    void finished();

private:
    QString hashFile(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return QString();

        QCryptographicHash hash(algo);
        char buf[1024 * 1024];
        while (!file.atEnd()) {
            if (stop) return QString();
            qint64 n = file.read(buf, sizeof(buf));
            if (n <= 0) break;
            hash.addData(QByteArrayView(buf, n));
        }
        return hash.result().toHex();
    }
};
#include "checksumdialog.moc"

// ---------------------------------------------------------------------------

ChecksumDialog::ChecksumDialog(const QStringList &files, QWidget *parent)
    : QDialog(parent), m_files(files)
{
    setWindowTitle(tr("File Checksums"));
    setMinimumSize(600, 300);
    setupUI();
}

ChecksumDialog::~ChecksumDialog()
{
    if (m_thread && m_thread->isRunning()) {
        if (m_worker) m_worker->stop = true;
        m_thread->quit();
        if (!m_thread->wait(3000)) {
            m_thread->terminate();
            m_thread->wait();
        }
    }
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
    if (m_thread && m_thread->isRunning()) return;   // already running

    m_table->setRowCount(0);
    QCryptographicHash::Algorithm hashAlgo;
    switch (m_algoCombo->currentIndex()) {
    case 0: hashAlgo = QCryptographicHash::Md5; break;
    case 1: hashAlgo = QCryptographicHash::Sha1; break;
    case 2: hashAlgo = QCryptographicHash::Sha256; break;
    default: hashAlgo = QCryptographicHash::Sha512; break;
    }

    ProgressDialog *progress = new ProgressDialog(
        tr("Calculating checksums..."), tr("Cancel"), 0, m_files.size(), this);
    progress->setAttribute(Qt::WA_DeleteOnClose);

    m_thread = new QThread(this);
    auto *worker = new HashWorker;
    worker->files = m_files;
    worker->algo = hashAlgo;
    worker->moveToThread(m_thread);
    m_worker = worker;

    connect(m_thread, &QThread::started, worker, &HashWorker::run);
    connect(worker, &HashWorker::oneDone, this,
            [this](const QString &fileName, const QString &checksum) {
                int row = m_table->rowCount();
                m_table->insertRow(row);
                m_table->setItem(row, 0, new QTableWidgetItem(fileName));
                m_table->setItem(row, 1, new QTableWidgetItem(checksum));
                m_table->setItem(row, 2,
                    new QTableWidgetItem(checksum.isEmpty() ? tr("Unreadable") : tr("OK")));
            });
    connect(worker, &HashWorker::oneDone, progress, [progress]() {
        progress->setValue(progress->value() + 1);
    });
    connect(progress, &ProgressDialog::canceled, worker, [worker]() { worker->stop = true; });

    connect(worker, &HashWorker::finished, m_thread, &QThread::quit);
    connect(worker, &HashWorker::finished, worker, &QObject::deleteLater);
    connect(worker, &HashWorker::finished, this, [this, progress]() {
        progress->close();
        m_statusLabel->setText(tr("Calculated %1 checksums.").arg(m_table->rowCount()));
    });
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this]() { m_thread = nullptr; m_worker = nullptr; });

    m_thread->start();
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
