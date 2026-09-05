#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;
class QLabel;
class QPushButton;

/**
 * @brief Themed "create directory" dialog with a live preview of the new path.
 */
class CreateDirDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CreateDirDialog(const QString &baseDir, QWidget *parent = nullptr);

    /// Returns the entered directory name. Empty if cancelled/invalid.
    QString dirName() const;

private:
    void updatePreview();

    QString m_baseDir;
    QLineEdit *m_nameEdit;
    QLabel *m_previewLabel;
    QPushButton *m_okBtn;
};
