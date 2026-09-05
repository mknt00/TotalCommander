#ifndef ARCHIVEBROWSERDIALOG_H
#define ARCHIVEBROWSERDIALOG_H

#include <QDialog>
#include <QTableWidget>
#include <QLabel>
#include <QCheckBox>
#include <QPointer>
#include <QThread>
#include <QList>

#include "archivecontent.h"

class QPushButton;

/**
 * @brief Browses an archive like a folder: navigate virtual directories,
 *        double-click a file to preview it in the built-in editor, and
 *        selectively extract entries to a chosen destination.
 */
class ArchiveBrowserDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ArchiveBrowserDialog(const QString &archivePath,
                                  const QString &defaultDestDir,
                                  QWidget *parent = nullptr);
    ~ArchiveBrowserDialog() override;

private slots:
    void onListed(QList<ArchiveEntry> entries, const QString &error);
    void onItemDoubleClicked(int row, int column);
    void goUp();
    void extractSelected();
    void extractAll();
    void onExtractProgress(int done, int total, const QString &current);
    void onExtractFinished(bool success, bool cancelled, const QString &errorDetail);

private:
    void setupUi();
    void populate();
    void previewEntry(const QString &path, qint64 size);
    void startExtraction(const QStringList &entryPaths);
    QStringList selectedEntryPaths() const;
    static QString formatSize(qint64 bytes);

    QString m_archivePath;
    QString m_defaultDest;
    ArchiveContent::Format m_format = ArchiveContent::Unknown;
    QList<ArchiveEntry> m_entries;   // complete listing (all levels)
    QString m_currentDir;            // "" = archive root

    QTableWidget *m_table = nullptr;
    QLabel *m_pathLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QCheckBox *m_overwriteCheck = nullptr;
    QPushButton *m_extractSelectedBtn = nullptr;
    QPushButton *m_extractAllBtn = nullptr;
    QPushButton *m_upBtn = nullptr;

    QThread *m_thread = nullptr;
    QPointer<ArchiveContent> m_worker;
};

#endif // ARCHIVEBROWSERDIALOG_H
