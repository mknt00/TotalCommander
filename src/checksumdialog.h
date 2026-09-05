#ifndef CHECKSUMDIALOG_H
#define CHECKSUMDIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QCryptographicHash>
#include <QFile>
#include <atomic>

class ChecksumDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ChecksumDialog(const QStringList &files, QWidget *parent = nullptr);
    ~ChecksumDialog();

private slots:
    void calculate();
    void verify();

private:
    void setupUI();

    QTableWidget *m_table;
    QComboBox *m_algoCombo;
    QLineEdit *m_verifyInput;
    QLabel *m_statusLabel;
    QStringList m_files;
    class HashWorker *m_worker = nullptr;
    class QThread *m_thread = nullptr;
};

#endif // CHECKSUMDIALOG_H
