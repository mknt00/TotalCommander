#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>

/**
 * @brief Creates ZIP archives or extracts archives in a background thread.
 *
 * Runs QuaZip / QProcess work off the GUI thread and reports progress for the
 * status bar. Extraction progress is indeterminate (total = 0).
 */
class ArchiveWorker : public QObject
{
    Q_OBJECT

public:
    enum Mode { Zip, Extract };

    explicit ArchiveWorker(QObject *parent = nullptr);

    void setRequestZip(const QString &zipFileName, const QStringList &sources);
    void setRequestExtract(const QString &archivePath, const QString &destDir,
                           bool overwrite, const QString &ext,
                           const QString &compoundExt);

public slots:
    void run();
    void cancel();

signals:
    void progress(int done, int total, const QString &currentFile);
    void finished(bool success, bool cancelled, const QString &errorDetail);

private:
    bool createZip();
    bool extractArchive();
    bool extractZip();
    bool runExternalTool(const QString &cmd, const QStringList &args);
    bool addDirectoryToZip(class QuaZip &zip, const QString &dirPath,
                           const QString &basePath);

    Mode m_mode;
    QString m_zipFileName;
    QStringList m_sources;
    QString m_archivePath;
    QString m_destDir;
    bool m_overwrite = false;
    QString m_ext;
    QString m_compoundExt;
    std::atomic_bool m_cancel{false};
    QString m_errorDetail;
};
