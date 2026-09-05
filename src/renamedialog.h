#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;
class QLabel;
class QPushButton;

/**
 * @brief Themed rename dialog with a live preview of the resulting path.
 */
class RenameDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RenameDialog(const QString &oldPath, QWidget *parent = nullptr);

    /// Returns the new file name (not the full path). Empty if unchanged.
    QString newName() const;

private:
    void updatePreview();

    QString m_dir;
    QString m_oldName;
    QLineEdit *m_nameEdit;
    QLabel *m_previewLabel;
    QPushButton *m_okBtn;
};
