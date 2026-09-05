#ifndef ARCHIVECONTENT_H
#define ARCHIVECONTENT_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QDateTime>
#include <atomic>

struct ArchiveEntry {
    QString path;          // '/'-separated path inside the archive
    bool isDir = false;
    qint64 size = 0;
    QDateTime modified;
};
Q_DECLARE_METATYPE(ArchiveEntry)

/**
 * @brief Reads and extracts archive contents for the archive browser.
 *
 * Supports ZIP (QuaZip), tar/tar.gz/tgz/tar.bz2/tbz2/tar.xz/txz (system tar)
 * and 7z/rar (7z/unrar tools). Runs as a worker object on a QThread:
 * load() reports the full entry list, extract() extracts a selection of
 * entries preserving their archive-relative layout under a destination dir.
 */
class ArchiveContent : public QObject
{
    Q_OBJECT

public:
    enum Format { Unknown, Zip, Tar, SevenZip, Rar };

    static Format detectFormat(const QString &filePath);
    static bool isArchiveFile(const QString &filePath);
    static QString formatName(Format format);

    explicit ArchiveContent(QObject *parent = nullptr);

    void setArchive(const QString &filePath);
    void cancel() { m_cancel.store(true); }

    // Synchronous single-entry extraction used for preview (GUI thread).
    // Extracts to a cache-dir subfolder and returns the extracted file path,
    // or an empty string with *error set. Old previews (7+ days) are purged.
    QString extractEntryToTemp(const QString &entryPath, QString *error);

public slots:
    void load();
    void extract(const QStringList &entryPaths, const QString &destDir, bool overwrite);

signals:
    void listed(QList<ArchiveEntry> entries, QString error);
    void extractProgress(int done, int total, const QString &current);
    void extractFinished(bool success, bool cancelled, const QString &errorDetail);

private:
    QList<ArchiveEntry> listZip(QString *error);
    QList<ArchiveEntry> listTar(QString *error);
    QList<ArchiveEntry> listSevenZip(QString *error);
    QList<ArchiveEntry> listRar(QString *error);

    bool extractZipEntries(const QStringList &entryPaths, const QString &destDir,
                           bool overwrite, QString *error, bool *cancelled);
    bool extractTarEntries(const QStringList &entryPaths, const QString &destDir,
                           bool overwrite, QString *error, bool *cancelled);
    bool extractToolEntries(const QString &tool, const QStringList &toolArgs,
                            const QStringList &entryPaths, const QString &destDir,
                            bool overwrite, QString *error, bool *cancelled);

    QString m_filePath;
    Format m_format = Unknown;
    std::atomic_bool m_cancel{false};
};

#endif // ARCHIVECONTENT_H
