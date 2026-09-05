#include "archiveworker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QIODevice>
#include <quazip.h>
#include <quazipfile.h>
#include <quazipnewinfo.h>

ArchiveWorker::ArchiveWorker(QObject *parent)
    : QObject(parent)
{
}

// Copy in chunks so huge files never sit fully in memory.
// Returns an empty string on success, otherwise a description of what failed
// (read errors vs. write errors are reported separately).
static QString streamCopy(QIODevice &in, QIODevice &out)
{
    char buf[256 * 1024];
    while (!in.atEnd()) {
        qint64 n = in.read(buf, sizeof(buf));
        if (n < 0)
            return QObject::tr("Failed to read source data: %1").arg(in.errorString());
        if (out.write(buf, n) != n)
            return QObject::tr("Failed to write destination data: %1").arg(out.errorString());
    }
    return QString();
}

// A zip entry's relative path must never escape the extraction directory
// (zip-slip): reject absolute paths, drive letters, and ".." segments.
static bool isSafeArchivePath(const QString &relPath)
{
    if (relPath.startsWith('/') || relPath.startsWith('\\') || relPath.contains(':'))
        return false;
    const QStringList parts = relPath.split('/', Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part == "..")
            return false;
    }
    return true;
}

void ArchiveWorker::setRequestZip(const QString &zipFileName, const QStringList &sources)
{
    m_mode = Zip;
    m_zipFileName = zipFileName;
    m_sources = sources;
}

void ArchiveWorker::setRequestExtract(const QString &archivePath, const QString &destDir,
                                      bool overwrite, const QString &ext,
                                      const QString &compoundExt)
{
    m_mode = Extract;
    m_archivePath = archivePath;
    m_destDir = destDir;
    m_overwrite = overwrite;
    m_ext = ext;
    m_compoundExt = compoundExt;
}

void ArchiveWorker::run()
{
    bool success;
    if (m_mode == Zip)
        success = createZip();
    else
        success = extractArchive();
    emit finished(success, m_cancel.load(), m_errorDetail);
}

void ArchiveWorker::cancel()
{
    m_cancel.store(true);
}

bool ArchiveWorker::createZip()
{
    int total = m_sources.size();
    bool success = true;
    bool cancelled = false;
    {
        QuaZip zip(m_zipFileName);
        if (!zip.open(QuaZip::mdCreate)) {
            m_errorDetail = tr("Failed to create ZIP file.");
            return false;
        }
        // Use UTF-8 for filenames to support Chinese and other Unicode names
        zip.setFileNameCodec("UTF-8");

        int done = 0;
        for (const QString &filePath : m_sources) {
            if (m_cancel.load()) { cancelled = true; break; }
            QFileInfo fileInfo(filePath);
            if (fileInfo.isDir()) {
                if (!addDirectoryToZip(zip, filePath, fileInfo.fileName()))
                    success = false;
            } else {
                QFile inFile(filePath);
                if (!inFile.open(QIODevice::ReadOnly)) {
                    // A skipped file must not produce a silently incomplete
                    // archive that is still reported as successful.
                    success = false;
                    m_errorDetail = tr("Could not read %1: %2")
                                        .arg(filePath, inFile.errorString());
                    done++;
                    emit progress(done, total, filePath);
                    continue;
                }

                QuaZipFile outFile(&zip);
                QuaZipNewInfo info(fileInfo.fileName(), filePath);
                if (!outFile.open(QIODevice::WriteOnly, info)) {
                    inFile.close();
                    success = false;
                    m_errorDetail = tr("Failed to create ZIP file.");
                    break;
                }
                QString err = streamCopy(inFile, outFile);
                outFile.close();
                inFile.close();
                if (!err.isEmpty()) {
                    success = false;
                    m_errorDetail = err;
                    break;
                }
            }
            done++;
            emit progress(done, total, filePath);
        }
        zip.close();
    }

    if (cancelled) {
        QFile::remove(m_zipFileName); // remove incomplete archive
        return false;
    }
    return success;
}

bool ArchiveWorker::extractArchive()
{
    emit progress(0, 0, tr("Extracting archive..."));

    QDir().mkpath(m_destDir);
    bool success = false;

    if (m_ext == "zip") {
        success = extractZip();
    } else if (m_ext == "rar" || m_ext == "7z") {
        QString cmd = (m_ext == "rar") ? "unrar" : "7z";
        QStringList args;
        if (m_ext == "rar") {
            args << "x" << (m_overwrite ? "-o+" : "-o-") << "-y"
                 << m_archivePath << m_destDir + "/";
        } else {
            args << "x" << "-o" + m_destDir
                 << (m_overwrite ? "-aoa" : "-aos") << "-y" << m_archivePath;
        }
        success = runExternalTool(cmd, args);
    } else if (m_ext == "tar" || m_compoundExt == "tar.gz" || m_compoundExt == "tar.bz2") {
        QStringList args;
        args << "xf" << m_archivePath << "-C" << m_destDir;
        if (m_overwrite) args << "--overwrite";
        else args << "--skip-old-files";
        if (m_compoundExt == "tar.gz") args.prepend("-z");
        else if (m_compoundExt == "tar.bz2") args.prepend("-j");

        success = runExternalTool("tar", args);
    } else {
        m_errorDetail = tr("Unsupported archive format.");
    }

    return success;
}

// Per-entry ZIP extraction: honors m_cancel, honors m_overwrite (JlCompress
// always overwrites), and validates every path so entries cannot escape the
// destination directory.
bool ArchiveWorker::extractZip()
{
    QuaZip zip(m_archivePath);
    if (!zip.open(QuaZip::mdUnzip)) {
        m_errorDetail = tr("The archive may be corrupted or not a valid ZIP.");
        return false;
    }
    // Our own archives store UTF-8 names; use the same codec here so names
    // round-trip regardless of what wrote the archive.
    zip.setFileNameCodec("UTF-8");

    const QStringList names = zip.getFileNameList();
    const int total = names.size();
    bool success = true;
    int done = 0;

    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        if (m_cancel.load()) { success = false; break; }

        QString name = zip.getCurrentFileName();
        bool isDir = name.endsWith('/');
        while (name.endsWith('/')) name.chop(1);
        if (name.isEmpty()) { done++; continue; }

        if (!isSafeArchivePath(name)) {
            success = false;
            m_errorDetail = tr("Skipping unsafe archive entry: %1").arg(name);
            done++;
            emit progress(done, total, name);
            continue;
        }

        QString target = QDir(m_destDir).absoluteFilePath(name);
        if (isDir) {
            QDir().mkpath(target);
        } else {
            QDir().mkpath(QFileInfo(target).absolutePath());
            if (QFileInfo::exists(target) && !m_overwrite) {
                done++;
                emit progress(done, total, name);
                continue;
            }
            QFile dstFile(target);
            if (!dstFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                success = false;
                m_errorDetail = tr("Could not write %1: %2").arg(target, dstFile.errorString());
                done++;
                emit progress(done, total, name);
                continue;
            }
            QuaZipFile srcFile(&zip);
            if (!srcFile.open(QIODevice::ReadOnly)) {
                dstFile.close();
                success = false;
                m_errorDetail = tr("The archive may be corrupted (entry %1).").arg(name);
                done++;
                emit progress(done, total, name);
                continue;
            }
            QString err = streamCopy(srcFile, dstFile);
            srcFile.close();
            dstFile.close();
            if (!err.isEmpty()) {
                success = false;
                m_errorDetail = err;
                done++;
                emit progress(done, total, name);
                continue;
            }
        }
        done++;
        emit progress(done, total, name);
    }
    if (zip.isOpen())
        zip.close();

    if (m_cancel.load())
        return false;
    return success;
}

// Runs an external extraction tool. Waits on the running state (a missing
// binary makes waitForFinished return false immediately — looping on it
// would spin forever) and surfaces stderr in the error detail.
bool ArchiveWorker::runExternalTool(const QString &cmd, const QStringList &args)
{
    QProcess proc;
    proc.start(cmd, args);
    if (!proc.waitForStarted(5000)) {
        m_errorDetail = tr("Could not start \"%1\". Please make sure the tool is installed.")
                            .arg(cmd);
        return false;
    }
    while (proc.state() == QProcess::Running) {
        if (m_cancel.load()) {
            proc.kill();
            proc.waitForFinished(2000);
            return false;
        }
        proc.waitForFinished(100);
    }
    if (proc.exitStatus() != QProcess::NormalExit) {
        m_errorDetail = tr("Command \"%1\" crashed.").arg(cmd);
        return false;
    }
    if (proc.exitCode() != 0) {
        QString stderrOut = QString::fromLocal8Bit(proc.readAllStandardError()).simplified();
        m_errorDetail = tr("Command \"%1\" failed (exit code %2). The archive may be "
                           "corrupted or the tool is not installed.")
                            .arg(cmd)
                            .arg(proc.exitCode());
        if (!stderrOut.isEmpty())
            m_errorDetail += "\n" + stderrOut.left(500);
        return false;
    }
    return true;
}

// Adds a directory tree to the archive. Returns false when any entry could
// not be read or written, so an incomplete archive is never reported as OK.
bool ArchiveWorker::addDirectoryToZip(QuaZip &zip, const QString &dirPath, const QString &basePath)
{
    if (m_cancel.load()) return false;
    QDir dir(dirPath);
    bool allOk = true;
    for (const QFileInfo &fileInfo : dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (m_cancel.load()) return false;
        QString entryPath = basePath + "/" + fileInfo.fileName();
        if (fileInfo.isDir()) {
            if (!addDirectoryToZip(zip, fileInfo.absoluteFilePath(), entryPath))
                allOk = false;
        } else {
            QFile inFile(fileInfo.absoluteFilePath());
            if (!inFile.open(QIODevice::ReadOnly)) {
                allOk = false;
                m_errorDetail = tr("Could not read %1: %2")
                                    .arg(fileInfo.absoluteFilePath(), inFile.errorString());
                continue;
            }

            QuaZipFile outFile(&zip);
            QuaZipNewInfo info(entryPath, fileInfo.absoluteFilePath());
            if (!outFile.open(QIODevice::WriteOnly, info)) {
                inFile.close();
                allOk = false;
                m_errorDetail = tr("Failed to create ZIP file.");
                continue;
            }
            QString err = streamCopy(inFile, outFile);
            outFile.close();
            inFile.close();
            if (!err.isEmpty()) {
                allOk = false;
                m_errorDetail = err;
            }
        }
    }
    return allOk;
}
