#include "splitmergedialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>

SplitMergeDialog::SplitMergeDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Split / Merge Files"));
    setMinimumSize(500, 250);
    setupUI();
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

void SplitMergeDialog::splitFile()
{
    QString input = m_inputPath->text();
    QString output = m_outputPath->text();
    if (input.isEmpty() || output.isEmpty()) return;

    qint64 chunkSize = m_chunkSize->text().toLongLong();
    int unit = m_chunkUnit->currentIndex();
    for (int i = 0; i < unit; i++) chunkSize *= 1024;

    QFile inFile(input);
    if (!inFile.open(QIODevice::ReadOnly)) return;

    qint64 totalSize = inFile.size();
    qint64 chunks = (totalSize + chunkSize - 1) / chunkSize;
    m_progress->setMaximum(chunks);

    for (qint64 i = 0; i < chunks; i++) {
        QString outName = QString("%1.part%2").arg(output).arg(i, 3, 10, QChar('0'));
        QFile outFile(outName);
        outFile.open(QIODevice::WriteOnly);
        outFile.write(inFile.read(chunkSize));
        outFile.close();
        m_progress->setValue(i + 1);
    }
    inFile.close();
    m_statusLabel->setText(tr("Split into %1 parts.").arg(chunks));
    QMessageBox::information(this, tr("Split"), tr("File split into %1 parts.").arg(chunks));
}

void SplitMergeDialog::mergeFiles()
{
    QString input = m_inputPath->text();
    QString output = m_outputPath->text();
    if (input.isEmpty() || output.isEmpty()) return;

    QFileInfo fi(input);
    QString baseName = fi.absolutePath() + "/" + fi.baseName();

    QFile outFile(output);
    if (!outFile.open(QIODevice::WriteOnly)) return;

    int part = 0;
    qint64 total = 0;
    while (true) {
        QString partName = QString("%1.part%2").arg(output == m_outputPath->text() ? fi.absolutePath() + "/" + fi.baseName() : m_inputPath->text())
            .arg(part, 3, 10, QChar('0'));
        // Try simpler: input is the first part
        QString inPath = part == 0 ? input : QString("%1.part%2").arg(
            input.mid(0, input.lastIndexOf('.'))).arg(part, 3, 10, QChar('0'));
        QFile partFile(inPath);
        if (!partFile.exists()) break;
        partFile.open(QIODevice::ReadOnly);
        QByteArray data = partFile.readAll();
        outFile.write(data);
        total += data.size();
        partFile.close();
        part++;
    }
    outFile.close();
    m_statusLabel->setText(tr("Merged %1 parts (%2 bytes).").arg(part).arg(total));
    QMessageBox::information(this, tr("Merge"), tr("Merged %1 parts.").arg(part));
}
