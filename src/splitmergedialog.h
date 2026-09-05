#ifndef SPLITMERGEDIALOG_H
#define SPLITMERGEDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QComboBox>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QThread>

class SplitMergeWorker;

class SplitMergeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SplitMergeDialog(QWidget *parent = nullptr);
    void setInputFile(const QString &path);
    ~SplitMergeDialog();

private slots:
    void splitFile();
    void mergeFiles();
    void browseInput();
    void browseOutput();

private:
    enum OpMode { SplitOp, MergeOp };
    void setupUI();
    void runWorker(OpMode mode);

    QLineEdit *m_inputPath;
    QLineEdit *m_outputPath;
    QLineEdit *m_chunkSize;
    QComboBox *m_chunkUnit;
    QPushButton *m_splitBtn;
    QPushButton *m_mergeBtn;
    QProgressBar *m_progress;
    QLabel *m_statusLabel;

    QPointer<SplitMergeWorker> m_worker;
    QThread *m_thread = nullptr;
};

#endif // SPLITMERGEDIALOG_H
