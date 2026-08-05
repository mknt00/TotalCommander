#ifndef CHECKSUMDIALOG_H
#define CHECKSUMDIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QCryptographicHash>
#include <QFile>

class ChecksumDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ChecksumDialog(const QStringList &files, QWidget *parent = nullptr);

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
};

#endif // CHECKSUMDIALOG_H
