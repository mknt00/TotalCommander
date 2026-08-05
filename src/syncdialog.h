#ifndef SYNCDIALOG_H
#define SYNCDIALOG_H

#include <QDialog>
#include <QTreeWidget>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>

class SyncDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SyncDialog(const QString &leftDir, const QString &rightDir, QWidget *parent = nullptr);

private slots:
    void compare();
    void syncLeft();
    void syncRight();
    void syncBoth();

private:
    void setupUI();
    void addDiffItem(const QString &name, const QString &leftInfo, const QString &rightInfo,
                     const QString &action, int state);

    QLineEdit *m_leftDir;
    QLineEdit *m_rightDir;
    QTreeWidget *m_diffTree;
    QCheckBox *m_checkNewer;
    QCheckBox *m_checkContent;
    QLabel *m_statusLabel;
};

#endif // SYNCDIALOG_H
