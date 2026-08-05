#include "terminalwidget.h"
#include <QHBoxLayout>
#include <QFont>
#include <QDir>
#include <QLabel>

TerminalWidget::TerminalWidget(QWidget *parent) : QWidget(parent)
{
    setupUI();
}

void TerminalWidget::setupUI()
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_output = new QPlainTextEdit;
    m_output->setReadOnly(true);
    m_output->setFont(QFont("Monospace", 10));
    m_output->setStyleSheet("background: #1e1e1e; color: #00ff00; border: none;");
    layout->addWidget(m_output);

    QHBoxLayout *inputLayout = new QHBoxLayout;
    inputLayout->setContentsMargins(4, 4, 4, 4);
    QLabel *prompt = new QLabel("$");
    prompt->setStyleSheet("color: #00ff00; font-family: monospace;");
    inputLayout->addWidget(prompt);
    m_input = new QLineEdit;
    m_input->setStyleSheet("background: #2d2d2d; color: #ffffff; border: 1px solid #555; font-family: monospace;");
    inputLayout->addWidget(m_input);
    layout->addLayout(inputLayout);

    connect(m_input, &QLineEdit::returnPressed, this, &TerminalWidget::executeCommand);

    m_output->setPlainText(tr("Terminal ready. Type commands below.\n"));
}

void TerminalWidget::setWorkingDirectory(const QString &dir)
{
    m_workDir = dir;
    m_output->appendPlainText(tr("Working directory: %1\n").arg(dir));
}

void TerminalWidget::executeCommand()
{
    QString cmd = m_input->text().trimmed();
    if (cmd.isEmpty()) return;
    m_output->appendPlainText("$ " + cmd);
    m_input->clear();

    if (cmd.startsWith("cd ")) {
        QString newDir = cmd.mid(3).trimmed();
        if (QDir(newDir).exists()) {
            m_workDir = QDir(newDir).absolutePath();
            m_output->appendPlainText("Changed to: " + m_workDir + "\n");
        } else {
            m_output->appendPlainText("Directory not found: " + newDir + "\n");
        }
        return;
    }

    if (!m_process) {
        m_process = new QProcess(this);
        connect(m_process, &QProcess::readyReadStandardOutput, this, &TerminalWidget::readOutput);
        connect(m_process, &QProcess::readyReadStandardError, this, &TerminalWidget::readError);
        connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, &TerminalWidget::processFinished);
    }
    if (m_process->state() == QProcess::Running) {
        m_process->write((cmd + "\n").toUtf8());
    } else {
        m_process->setWorkingDirectory(m_workDir);
        m_process->start("bash", QStringList() << "-c" << cmd);
    }
}

void TerminalWidget::readOutput()
{
    if (m_process)
        m_output->appendPlainText(QString::fromUtf8(m_process->readAllStandardOutput()));
}

void TerminalWidget::readError()
{
    if (m_process)
        m_output->appendPlainText(QString::fromUtf8(m_process->readAllStandardError()));
}

void TerminalWidget::processFinished()
{
    m_output->appendPlainText("\n");
}
