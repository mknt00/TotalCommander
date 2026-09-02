#include "archiveworker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QIODevice>
#include <quazip.h>
#include <quazipfile.h>
#include <quazipnewinfo.h>
#include <JlCompress.h>

ArchiveWorker::ArchiveWorker(QObject *parent)
    : QObject(parent)
{
}

// Copy in chunks so huge files never sit fully in memory.
static bool streamCopy(QIODevice &in, QIODevice &out)
{
    char buf[256 * 1024];
    while (!in.atEnd()) {
        qint64 n = in.read(buf, sizeof(buf));
        if (n <= 0 || out.write(buf, n) != n) return false;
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
                addDirectoryToZip(zip, filePath, fileInfo.fileName());
            } else {
                QFile inFile(filePath);
                if (!inFile.open(QIODevice::ReadOnly)) { done++; continue; }

                QuaZipFile outFile(&zip);
                QuaZipNewInfo info(fileInfo.fileName(), filePath);
                if (!outFile.open(QIODevice::WriteOnly, info)) {
                    inFile.close();
                    success = false;
                    m_errorDetail = tr("Failed to create ZIP file.");
                    break;
                }
                streamCopy(inFile, outFile);
                outFile.close();
                inFile.close();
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
        QStringList extracted = JlCompress::extractDir(m_archivePath, m_destDir);
        success = !extracted.isEmpty();
        if (!success)
            m_errorDetail = tr("The archive may be corrupted or not a valid ZIP.");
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
        QProcess proc;
        proc.start(cmd, args);
        while (!proc.waitForFinished(100)) {
            if (m_cancel.load()) { proc.kill(); break; }
        }
        success = (proc.exitCode() == 0);
        if (!success && proc.exitCode() != 0)
            m_errorDetail = tr("Command \"%1\" failed (exit code %2). "
                               "The archive may be corrupted or the tool is not installed.")
                                .arg(cmd)
                                .arg(proc.exitCode());
    } else if (m_ext == "tar" || m_compoundExt == "tar.gz" || m_compoundExt == "tar.bz2") {
        QStringList args;
        args << "xf" << m_archivePath << "-C" << m_destDir;
        if (m_overwrite) args << "--overwrite";
        else args << "--skip-old-files";
        if (m_compoundExt == "tar.gz") args.prepend("-z");
        else if (m_compoundExt == "tar.bz2") args.prepend("-j");

        QProcess proc;
        proc.start("tar", args);
        while (!proc.waitForFinished(100)) {
            if (m_cancel.load()) { proc.kill(); break; }
        }
        success = (proc.exitCode() == 0);
        if (!success && proc.exitCode() != 0)
            m_errorDetail = tr("Command \"tar\" failed (exit code %2).").arg(proc.exitCode());
    } else {
        m_errorDetail = tr("Unsupported archive format.");
    }

    return success;
}

void ArchiveWorker::addDirectoryToZip(QuaZip &zip, const QString &dirPath, const QString &basePath)
{
    if (m_cancel.load()) return;
    QDir dir(dirPath);
    for (const QFileInfo &fileInfo : dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (m_cancel.load()) return;
        QString entryPath = basePath + "/" + fileInfo.fileName();
        if (fileInfo.isDir()) {
            addDirectoryToZip(zip, fileInfo.absoluteFilePath(), entryPath);
        } else {
            QFile inFile(fileInfo.absoluteFilePath());
            if (!inFile.open(QIODevice::ReadOnly)) continue;

            QuaZipFile outFile(&zip);
            QuaZipNewInfo info(entryPath, fileInfo.absoluteFilePath());
            if (outFile.open(QIODevice::WriteOnly, info)) {
                streamCopy(inFile, outFile);
                outFile.close();
            }
            inFile.close();
        }
    }
}
