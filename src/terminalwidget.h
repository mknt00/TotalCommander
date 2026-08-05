#ifndef TERMINALWIDGET_H
#define TERMINALWIDGET_H

#include <QWidget>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QProcess>
#include <QVBoxLayout>
#include <QDir>

class TerminalWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget *parent = nullptr);
    void setWorkingDirectory(const QString &dir);

private slots:
    void executeCommand();
    void readOutput();
    void readError();
    void processFinished();

private:
    void setupUI();

    QPlainTextEdit *m_output;
    QLineEdit *m_input;
    QProcess *m_process;
    QString m_workDir;
};

#endif // TERMINALWIDGET_H
