#include "processdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>

ProcessDialog::ProcessDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Process Manager"));
    setMinimumSize(700, 400);
    setupUI();
    refresh();
}

void ProcessDialog::setupUI()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    QHBoxLayout *topLayout = new QHBoxLayout;
    topLayout->addWidget(new QLabel(tr("Search:")));
    m_searchBox = new QLineEdit;
    m_searchBox->setPlaceholderText(tr("Filter processes..."));
    topLayout->addWidget(m_searchBox);
    m_refreshBtn = new QPushButton(tr("Refresh"));
    topLayout->addWidget(m_refreshBtn);
    m_killBtn = new QPushButton(tr("Kill Process"));
    topLayout->addWidget(m_killBtn);
    mainLayout->addLayout(topLayout);

    m_table = new QTableWidget(0, 5);
    m_table->setHorizontalHeaderLabels({tr("PID"), tr("User"), tr("CPU%"), tr("MEM%"), tr("Command")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    mainLayout->addWidget(m_table);

    m_statusLabel = new QLabel;
    mainLayout->addWidget(m_statusLabel);

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &ProcessDialog::refresh);
    connect(m_refreshBtn, &QPushButton::clicked, this, &ProcessDialog::refresh);
    connect(m_killBtn, &QPushButton::clicked, this, &ProcessDialog::killSelected);
    connect(m_searchBox, &QLineEdit::textChanged, this, &ProcessDialog::searchFilter);
}

void ProcessDialog::refresh()
{
    loadProcesses();
    m_timer->start(3000); // auto-refresh every 3s
}

void ProcessDialog::loadProcesses()
{
    m_table->setRowCount(0);
    QProcess proc;
    proc.start("ps", QStringList() << "-eo" << "pid,user,pcpu,pmem,comm" << "--no-headers");
    proc.waitForFinished(5000);
    QString output = proc.readAllStandardOutput();
    QStringList lines = output.split('\n', Qt::SkipEmptyParts);

    for (const QString &line : lines) {
        QStringList parts = line.split(' ', Qt::SkipEmptyParts);
        if (parts.size() < 5) continue;
        int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(parts[0]));
        m_table->setItem(row, 1, new QTableWidgetItem(parts[1]));
        m_table->setItem(row, 2, new QTableWidgetItem(parts[2]));
        m_table->setItem(row, 3, new QTableWidgetItem(parts[3]));
        m_table->setItem(row, 4, new QTableWidgetItem(parts.mid(4).join(' ')));
    }
    m_statusLabel->setText(tr("%1 processes running.").arg(m_table->rowCount()));
}

void ProcessDialog::searchFilter()
{
    QString filter = m_searchBox->text().toLower();
    for (int i = 0; i < m_table->rowCount(); i++) {
        bool match = false;
        for (int j = 0; j < m_table->columnCount(); j++) {
            if (m_table->item(i, j)->text().toLower().contains(filter)) { match = true; break; }
        }
        m_table->setRowHidden(i, !match);
    }
}

void ProcessDialog::killSelected()
{
    int row = m_table->currentRow();
    if (row < 0) return;
    QString pid = m_table->item(row, 0)->text();
    if (QMessageBox::question(this, tr("Kill Process"),
        tr("Kill process %1?").arg(pid)) == QMessageBox::Yes) {
        QProcess::execute("kill", QStringList() << pid);
        refresh();
    }
}
