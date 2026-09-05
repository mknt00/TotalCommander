// This is a clean implementation of the two command line sections
// Left section: QLineEdit for left panel commands
// Right section: QLineEdit for right panel commands

void MainWindow::setupCommandLine(QVBoxLayout *layout)
{
    // Create a horizontal layout for the command line bar with two sections
    QWidget *commandLineWidget = new QWidget(this);
    QHBoxLayout *commandLineLayout = new QHBoxLayout(commandLineWidget);
    commandLineLayout->setContentsMargins(0, 0, 0, 0);
    commandLineLayout->setSpacing(0);

    // Left section - command input for left panel
    m_commandLineLeft = new QLineEdit(this);
    m_commandLineLeft->setPlaceholderText(tr("Left panel command...")));
    m_commandLineLeft->setStyleSheet(
        "QLineEdit {"
        "  background: white;"
        "  color: blue;"
        "  border: 1px solid #d0d0d0;"
        "  border-top: none;"
        "  border-radius: 0px;"
        "  padding: 4px 8px;"
        "  font-size: 13px;"
        "}"
    );

    // Right section - command input for right panel
    m_commandLine = new QLineEdit(this);
    m_commandLine->setPlaceholderText(tr("Right panel command..."));
    m_commandLine->setStyleSheet(
        "QLineEdit {"
        "  background: white;"
        "  color: blue;"
        "  border: 1px solid #d0d0d0;"
        "  border-top: none;"
        "  border-radius: 0px;"
        "  padding: 4px 8px;"
        "  font-size: 13px;"
        "}"
    );

    connect(m_commandLineLeft, &QLineEdit::returnPressed, this, [this]() {
        QString cmd = m_commandLineLeft->text().trimmed();
        if (cmd.isEmpty()) return;

        // Execute command on left panel's current directory
        QString workDir = m_leftPanel->currentDirectory();

        // Execute the command
        QProcess::startDetached("/bin/sh", QStringList() << "-c" << cmd, workDir);

        m_commandLineLeft->deselect();
    });

    connect(m_commandLine, &QLineEdit::returnPressed, this, [this]() {
        QString cmd = m_commandLine->text().trimmed();
        if (cmd.isEmpty()) return;

        // Execute command on right panel's current directory
        QString workDir = m_rightPanel->currentDirectory();

        // Execute the command
        QProcess::startDetached("/bin/sh", QStringList() << "-c" << cmd, workDir);

        m_commandLine->deselect();
    });

    commandLineLayout->addWidget(m_commandLineLeft);
    commandLineLayout->addWidget(m_commandLine);

    layout->addWidget(commandLineWidget);
}