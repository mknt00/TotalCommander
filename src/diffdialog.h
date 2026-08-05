#ifndef DIFFDIALOG_H
#define DIFFDIALOG_H

#include <QDialog>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QLabel>
#include <QFile>
#include <QTextStream>

class DiffDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DiffDialog(const QString &leftFile, const QString &rightFile, QWidget *parent = nullptr);

private:
    void setupUI();
    void loadAndCompare();

    QPlainTextEdit *m_leftEdit;
    QPlainTextEdit *m_rightEdit;
    QLabel *m_statusLabel;
    QString m_leftFile;
    QString m_rightFile;
};

#endif // DIFFDIALOG_H
