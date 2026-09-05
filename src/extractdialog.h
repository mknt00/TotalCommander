#pragma once

#include <QDialog>
#include <QString>

class QLineEdit;
class QCheckBox;
class QLabel;
class QDialogButtonBox;

/**
 * @brief Themed extract dialog: lets the user choose a destination folder and
 * extraction options before the (unchanged) extraction logic runs.
 */
class ExtractDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ExtractDialog(const QString &archivePath,
                           const QString &defaultDir,
                           QWidget *parent = nullptr);

    /// Final destination directory (already accounts for the subfolder option).
    QString destinationDir() const;
    bool extractToSubfolder() const;
    bool overwrite() const;

private:
    void browse();
    void updateUi();

    QString m_archivePath;
    QLineEdit *m_destEdit;
    QCheckBox *m_subfolderCheck;
    QCheckBox *m_overwriteCheck;
    QLabel *m_previewLabel;
    QDialogButtonBox *m_buttonBox;
};
