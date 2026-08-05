#ifndef PERMISSIONDIALOG_H
#define PERMISSIONDIALOG_H

#include <QDialog>
#include <QCheckBox>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QFileInfo>
#include <QProcess>

class PermissionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PermissionDialog(const QString &filePath, QWidget *parent = nullptr);

private slots:
    void apply();
    void updateOctal();

private:
    void setupUI();
    void loadPermissions();

    QString m_filePath;
    QCheckBox *m_ownerRead, *m_ownerWrite, *m_ownerExec;
    QCheckBox *m_groupRead, *m_groupWrite, *m_groupExec;
    QCheckBox *m_otherRead, *m_otherWrite, *m_otherExec;
    QCheckBox *m_setuid, *m_setgid, *m_sticky;
    QLineEdit *m_octalEdit;
    QLineEdit *m_ownerEdit;
    QLineEdit *m_groupEdit;
    QFileInfo *m_fi;
};

#endif // PERMISSIONDIALOG_H
