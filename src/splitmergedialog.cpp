#include "splitmergedialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QThread>
#include <QPointer>
#include <atomic>

// ---------------------------------------------------------------------------
// SplitMergeWorker — performs split/merge on a background thread.
// ---------------------------------------------------------------------------
class SplitMergeWorker : public QObject
{
    Q_OBJECT
public:
    enum Mode { Split, Merge };
    Mode mode;
    QString input, output;
    qint64 chunkSize = 0;
    std::atomic_bool stop{false};

public slots:
    void run()
    {
        if (mode == Split)
            emit finished(doSplit(), tr("Split"));
        else
            emit finished(doMerge(), tr("Merge"));
    }

signals:
    void progress(int done, int total);
    void finished(bool success, const QString &title);

private:
    // Copy in chunks so huge files never sit fully in memory.
    static bool streamCopy(QFile &in, QFile &out, qint64 bytes)
    {
        char buf[256 * 1024];
        qint64 remaining = bytes;
        while (remaining > 0) {
            qint64 n = in.read(buf, qMin<qint64>(sizeof(buf), remaining));
            if (n <= 0) return false;
            if (out.write(buf, n) != n) return false;
            remaining -= n;
        }
        return true;
    }

    bool doSplit()
    {
        QFile inFile(input);
        if (!inFile.open(QIODevice::ReadOnly)) {
            emit progress(0, 0);
            return false;
        }

        qint64 totalSize = inFile.size();
        if (totalSize == 0 || chunkSize <= 0) {
            inFile.close();
            return false;
        }
        qint64 chunks = (totalSize + chunkSize - 1) / chunkSize;
        emit progress(0, int(chunks));

        for (qint64 i = 0; i < chunks; i++) {
            if (stop) {
                inFile.close();
                return false;
            }
            QString outName = QStringLiteral("%1.part%2").arg(output).arg(i, 3, 10, QChar('0'));
            QFile outFile(outName);
            if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                inFile.close();
                return false;
            }
            qint64 thisChunk = qMin(chunkSize, totalSize - i * chunkSize);
            bool ok = streamCopy(inFile, outFile, thisChunk);
            outFile.close();
            if (!ok) {
                inFile.close();
                return false;
            }
            emit progress(int(i + 1), int(chunks));
        }
        inFile.close();
        return true;
    }

    bool doMerge()
    {
        // part 0 is the file the user selected; the remaining parts are
        // derived from its name without the last suffix:
        //   f.bin.part000 -> f.bin.part001, f.bin.part002, ...
        QFile outFile(output);
        if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;

        QString partBase = input.mid(0, input.lastIndexOf('.'));
        int part = 0;
        qint64 total = 0;
        while (true) {
            if (stop) {
                outFile.close();
                return false;
            }
            QString inPath = part == 0 ? input
                                       : QStringLiteral("%1.part%2").arg(partBase).arg(part, 3, 10, QChar('0'));
            QFile partFile(inPath);
            if (part == 0 && !partFile.exists()) {
                outFile.close();
                return false;
            }
            if (!partFile.exists()) break;
            if (!partFile.open(QIODevice::ReadOnly)) {
                outFile.close();
                return false;
            }
            char buf[256 * 1024];
            qint64 n;
            while ((n = partFile.read(buf, sizeof(buf))) > 0) {
                if (outFile.write(buf, n) != n) {
                    partFile.close();
                    outFile.close();
                    return false;
                }
                total += n;
            }
            partFile.close();
            part++;
            if (part > 0) emit progress(part, 0);
        }
        outFile.close();
        m_mergedParts = part;
        m_mergedBytes = total;
        return true;
    }

public:
    int m_mergedParts = 0;
    qint64 m_mergedBytes = 0;
};
#include "splitmergedialog.moc"

// ---------------------------------------------------------------------------

SplitMergeDialog::SplitMergeDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Split / Merge Files"));
    setMinimumSize(500, 250);
    setupUI();
}

SplitMergeDialog::~SplitMergeDialog()
{
    if (m_worker)
        m_worker->stop = true;
    if (m_thread && m_thread->isRunning()) {
        m_thread->quit();
        if (!m_thread->wait(3000)) {
            m_thread->terminate();
            m_thread->wait();
        }
    }
}

void SplitMergeDialog::setInputFile(const QString &path)
{
    m_inputPath->setText(path);
    m_statusLabel->setText(tr("Ready to split/merge: %1").arg(QFileInfo(path).fileName()));
}

void SplitMergeDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *inputLayout = new QHBoxLayout;
    inputLayout->addWidget(new QLabel(tr("Input:")));
    m_inputPath = new QLineEdit;
    inputLayout->addWidget(m_inputPath);
    QPushButton *browseBtn = new QPushButton(tr("Browse"));
    inputLayout->addWidget(browseBtn);
    mainLayout->addLayout(inputLayout);

    QHBoxLayout *outputLayout = new QHBoxLayout;
    outputLayout->addWidget(new QLabel(tr("Output:")));
    m_outputPath = new QLineEdit;
    outputLayout->addWidget(m_outputPath);
    QPushButton *outBrowseBtn = new QPushButton(tr("Browse"));
    outputLayout->addWidget(outBrowseBtn);
    mainLayout->addLayout(outputLayout);

    QHBoxLayout *sizeLayout = new QHBoxLayout;
    sizeLayout->addWidget(new QLabel(tr("Chunk size:")));
    m_chunkSize = new QLineEdit("100");
    sizeLayout->addWidget(m_chunkSize);
    m_chunkUnit = new QComboBox;
    m_chunkUnit->addItems({"KB", "MB", "GB"});
    m_chunkUnit->setCurrentIndex(1);
    sizeLayout->addWidget(m_chunkUnit);
    sizeLayout->addStretch();
    mainLayout->addLayout(sizeLayout);

    QHBoxLayout *btnLayout = new QHBoxLayout;
    m_splitBtn = new QPushButton(tr("Split"));
    m_mergeBtn = new QPushButton(tr("Merge"));
    btnLayout->addWidget(m_splitBtn);
    btnLayout->addWidget(m_mergeBtn);
    btnLayout->addStretch();
    mainLayout->addLayout(btnLayout);

    m_progress = new QProgressBar;
    mainLayout->addWidget(m_progress);

    m_statusLabel = new QLabel(tr("Select a file to split or merge."));
    mainLayout->addWidget(m_statusLabel);

    connect(browseBtn, &QPushButton::clicked, this, &SplitMergeDialog::browseInput);
    connect(outBrowseBtn, &QPushButton::clicked, this, &SplitMergeDialog::browseOutput);
    connect(m_splitBtn, &QPushButton::clicked, this, &SplitMergeDialog::splitFile);
    connect(m_mergeBtn, &QPushButton::clicked, this, &SplitMergeDialog::mergeFiles);
}

void SplitMergeDialog::browseInput()
{
    QString f = QFileDialog::getOpenFileName(this, tr("Select File"));
    if (!f.isEmpty()) m_inputPath->setText(f);
}

void SplitMergeDialog::browseOutput()
{
    QString f = QFileDialog::getSaveFileName(this, tr("Output File"));
    if (!f.isEmpty()) m_outputPath->setText(f);
}

// Shared plumbing for both operations: run the worker on a background thread
// and keep the progress bar painting while it works.
void SplitMergeDialog::runWorker(OpMode mode)
{
    if (m_thread && m_thread->isRunning()) {
        QMessageBox::information(this, tr("Busy"), tr("An operation is already running."));
        return;
    }

    auto *worker = new SplitMergeWorker;
    worker->mode = (mode == SplitOp) ? SplitMergeWorker::Split : SplitMergeWorker::Merge;
    worker->input = m_inputPath->text();
    worker->output = m_outputPath->text();
    qint64 chunkSize = m_chunkSize->text().toLongLong();
    for (int i = 0; i < m_chunkUnit->currentIndex(); i++) chunkSize *= 1024;
    worker->chunkSize = chunkSize;
    m_worker = worker;

    m_thread = new QThread(this);
    worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, worker, &SplitMergeWorker::run);
    connect(worker, &SplitMergeWorker::progress, this, [this](int done, int total) {
        if (total > 0) {
            m_progress->setRange(0, total);
            m_progress->setValue(done);
        } else {
            m_progress->setRange(0, 0);  // indeterminate while merging
        }
    });
    connect(worker, &SplitMergeWorker::finished, this,
            [this, worker](bool success, const QString &title) {
        m_splitBtn->setEnabled(true);
        m_mergeBtn->setEnabled(true);
        if (worker->stop) {
            m_statusLabel->setText(tr("Cancelled."));
        } else if (success && title == tr("Split")) {
            qint64 chunks = (worker->chunkSize > 0)
                ? (QFileInfo(worker->input).size() + worker->chunkSize - 1) / worker->chunkSize
                : 0;
            m_statusLabel->setText(tr("Split into %1 parts.").arg(chunks));
            QMessageBox::information(this, title, tr("File split into %1 parts.").arg(chunks));
        } else if (success) {
            m_statusLabel->setText(tr("Merged %1 parts (%2 bytes).")
                .arg(worker->m_mergedParts).arg(worker->m_mergedBytes));
            QMessageBox::information(this, title, tr("Merged %1 parts.").arg(worker->m_mergedParts));
        } else {
            m_statusLabel->setText(tr("Operation failed (check paths and permissions)."));
            QMessageBox::warning(this, title, tr("Operation failed (check paths and permissions)."));
        }
    });
    connect(worker, &SplitMergeWorker::finished, m_thread, &QThread::quit);
    connect(worker, &SplitMergeWorker::finished, worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this]() { m_thread = nullptr; });

    m_progress->reset();
    m_splitBtn->setEnabled(false);
    m_mergeBtn->setEnabled(false);
    m_thread->start();
}

void SplitMergeDialog::splitFile()
{
    if (m_inputPath->text().isEmpty() || m_outputPath->text().isEmpty()) return;
    runWorker(SplitOp);
}

void SplitMergeDialog::mergeFiles()
{
    if (m_inputPath->text().isEmpty() || m_outputPath->text().isEmpty()) return;
    runWorker(MergeOp);
}
