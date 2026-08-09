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

class SplitMergeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SplitMergeDialog(QWidget *parent = nullptr);
    void setInputFile(const QString &path);

private slots:
    void splitFile();
    void mergeFiles();
    void browseInput();
    void browseOutput();

private:
    void setupUI();

    QLineEdit *m_inputPath;
    QLineEdit *m_outputPath;
    QLineEdit *m_chunkSize;
    QComboBox *m_chunkUnit;
    QPushButton *m_splitBtn;
    QPushButton *m_mergeBtn;
    QProgressBar *m_progress;
    QLabel *m_statusLabel;
};

#endif // SPLITMERGEDIALOG_H
