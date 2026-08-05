#ifndef PROCESSDIALOG_H
#define PROCESSDIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QTimer>
#include <QProcess>

class ProcessDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProcessDialog(QWidget *parent = nullptr);

private slots:
    void refresh();
    void killSelected();
    void searchFilter();

private:
    void setupUI();
    void loadProcesses();

    QTableWidget *m_table;
    QLineEdit *m_searchBox;
    QPushButton *m_refreshBtn;
    QPushButton *m_killBtn;
    QLabel *m_statusLabel;
    QTimer *m_timer;
};

#endif // PROCESSDIALOG_H
