#ifndef BATCHRENAMEDIALOG_H
#define BATCHRENAMEDIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QStringList>

class BatchRenameDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BatchRenameDialog(const QStringList &files, QWidget *parent = nullptr);

private slots:
    void preview();
    void apply();

private:
    void setupUI();

    QTableWidget *m_table;
    QLineEdit *m_pattern;
    QLineEdit *m_replace;
    QComboBox *m_modeCombo;
    QLineEdit *m_startNum;
    QLabel *m_previewLabel;
    QStringList m_files;
};

#endif // BATCHRENAMEDIALOG_H
