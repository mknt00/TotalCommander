#include "fileopworker.h"
#include "fileoperationservice.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QEventLoop>
#include <QDateTime>
#include <QTemporaryFile>

#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>

FileOpWorker::FileOpWorker(QObject *parent)
    : QObject(parent)
{
}

void FileOpWorker::setRequest(Mode mode, const QStringList &sources, const QString &destDir,
                              bool permanent)
{
    m_mode = mode;
    m_sources = sources;
    m_destDir = destDir;
    m_permanent = permanent;
}

void FileOpWorker::run()
{
    int total = (m_mode == Delete)
        ? m_sources.size()
        : FileOperationService::countFiles(m_sources);
    int done = 0;
    int success = 0;
    int failed = 0;
    bool cancelled = false;

    for (const QString &srcPath : m_sources) {
        if (m_cancel.load()) { cancelled = true; break; }

        // ---- Delete ----
        if (m_mode == Delete) {
            QFileInfo fi(srcPath);
            bool ok = false;
            if (m_permanent) {
                // Shift+Delete: permanent removal, no trash
                ok = fi.isDir() ? QDir(srcPath).removeRecursively() : QFile::remove(srcPath);
            } else {
                ok = QFile::moveToTrash(srcPath);
                if (!ok) {
                    // Never fall back to a permanent delete: the user asked for
                    // the trash, so losing the file outright is unacceptable.
                    failed++;
                    emit failure(srcPath,
                        tr("Could not move to trash. Use Shift+Delete to remove permanently."));
                    done++;
                    reportProgress(done, total, srcPath);
                    continue;
                }
            }
            if (ok) {
                success++;
            } else {
                failed++;
                QString reason = fi.isWritable()
                    ? tr("The file may be in use or locked by another process.")
                    : tr("No write permission for this item.");
                emit failure(srcPath, reason);
            }
            done++;
            reportProgress(done, total, srcPath);
            continue;
        }

        // ---- Copy / Move ----
        QFileInfo fi(srcPath);
        QString destPath = QDir(m_destDir).absoluteFilePath(fi.fileName());

        // Same-dir guard
        if (QFileInfo(destPath).canonicalFilePath() == fi.canonicalFilePath()) {
            done++;
            reportProgress(done, total, srcPath);
            continue;
        }

        // Refuse to copy/move a directory into its own subtree — that would
        // recurse until the disk fills up. The destination usually does not
        // exist yet, so fall back to the cleaned absolute path when the
        // canonical one is unavailable.
        if (fi.isDir()) {
            QString srcCanon = fi.canonicalFilePath();
            if (srcCanon.isEmpty()) srcCanon = fi.absoluteFilePath();
            QString destCanon = QFileInfo(m_destDir).canonicalFilePath();
            if (destCanon.isEmpty()) destCanon = QDir(m_destDir).absolutePath();
            if (isInsideDir(destCanon, srcCanon)) {
                failed++;
                emit failure(srcPath, tr("Cannot copy/move a folder into itself."));
                done++;
                reportProgress(done, total, srcPath);
                continue;
            }
        }

        // Overwrite confirmation (routed to the UI thread)
        bool destExists = QFileInfo::exists(destPath);
        if (destExists) {
            askOverwrite(destPath);
            if (m_overwriteReply == 2) { cancelled = true; break; }       // Cancel
            if (m_overwriteReply == 1) {                                  // No → skip
                done++;
                reportProgress(done, total, srcPath);
                continue;
            }
        }

        bool ok = false;
        if (fi.isDir()) {
            if (m_mode == Move && !destExists && QFile::rename(srcPath, destPath)) {
                ok = true;  // same filesystem: atomic rename, no copying
            } else {
                // Merge into the existing folder instead of wiping it first:
                // deleting the destination up-front loses everything if the
                // copy later fails. Conflicting files are prompted for inside
                // copyDirRecursive().
                QDir().mkpath(destPath);
                ok = copyDirRecursive(srcPath, destPath, done, total);
                if (m_cancel.load()) { cancelled = true; break; }
                if (m_mode == Move && ok) {
                    // Move semantics: remove the source, don't trash it.
                    if (!QDir(srcPath).removeRecursively()) {
                        emit failure(srcPath,
                            tr("Copied, but the original could not be removed (permission denied)."));
                        ok = false;
                    }
                }
            }
        } else {
            if (m_mode == Move && !destExists && QFile::rename(srcPath, destPath)) {
                ok = true;  // same filesystem: atomic rename, no copying
            } else {
                // Staged copy: the existing destination is only replaced once
                // the new data is fully on disk, so a failed copy (disk full,
                // permissions) never destroys the old file.
                QString err = copyChunked(srcPath, destPath, destExists);
                if (err.isEmpty()) {
                    ok = true;
                    if (m_mode == Move && !QFile::remove(srcPath)) {
                        ok = false;
                        emit failure(srcPath,
                            tr("Copied, but the original could not be removed (permission denied)."));
                    }
                } else {
                    failed++;
                    emit failure(srcPath, err);
                }
            }
            done++;
            reportProgress(done, total, srcPath);
        }

        if (ok) success++;
    }

    emit finished(success, failed, cancelled);
}

bool FileOpWorker::isInsideDir(const QString &child, const QString &parent)
{
    if (child.isEmpty() || parent.isEmpty())
        return false;
    if (child == parent)
        return true;
    return child.startsWith(parent + QLatin1Char('/'));
}

void FileOpWorker::cancel()
{
    m_cancel.store(true);
}

void FileOpWorker::overwriteReply(int reply)
{
    m_overwriteReply = reply;
    emit overwriteReplySet();
}

bool FileOpWorker::copyDirRecursive(const QString &src, const QString &dst, int &done, int total)
{
    if (m_cancel.load()) return false;
    QDir srcDir(src);
    QDir dstDir(dst);
    bool allOk = true;
    for (const QString &entry : srcDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (m_cancel.load()) return false;
        QString srcE = srcDir.absoluteFilePath(entry);
        QString dstE = dstDir.absoluteFilePath(entry);
        QFileInfo sfi(srcE);
        if (sfi.isSymLink()) {
            // Recreate the link instead of following it: copying through a
            // cyclic symlink recurses forever, and duplicating the target's
            // whole subtree is not what copying a link means.
            QFile::remove(dstE);
            if (!QFile::link(sfi.symLinkTarget(), dstE)) {
                allOk = false;
                emit failure(srcE, tr("Failed to create symbolic link."));
            }
            done++;
            reportProgress(done, total, srcE);
        } else if (sfi.isDir()) {
            QDir().mkpath(dstE);
            if (!copyDirRecursive(srcE, dstE, done, total)) allOk = false;
        } else {
            if (QFileInfo::exists(dstE)) {
                askOverwrite(dstE);
                if (m_overwriteReply == 2) { m_cancel.store(true); return false; }
                if (m_overwriteReply == 1) { done++; continue; }  // No → skip
            }
            QString err = copyChunked(srcE, dstE, QFileInfo::exists(dstE));
            if (!err.isEmpty()) {
                allOk = false;
                emit failure(srcE, err);
                if (m_cancel.load()) return false;
            }
            done++;
            reportProgress(done, total, srcE);
        }
    }
    return allOk;
}

void FileOpWorker::askOverwrite(const QString &destPath)
{
    m_overwriteReply = -1;
    QEventLoop loop;
    connect(this, &FileOpWorker::overwriteReplySet, &loop, &QEventLoop::quit);
    emit overwriteRequested(destPath);
    if (m_overwriteReply == -1)
        loop.exec(); // wait for the UI reply (queued) unless it came synchronously
}

void FileOpWorker::reportProgress(int done, int total, const QString &cur)
{
    // Throttle signal emission so huge trees don't flood the UI event queue.
    if (m_lastProgressDone == 0 || done == total || done - m_lastProgressDone >= 50) {
        m_lastProgressDone = done;
        emit progress(done, total, cur);
    }
}

QString FileOpWorker::copyChunked(const QString &srcPath, const QString &destPath, bool staged)
{
    QString finalDest = destPath;
    QString tmpPath;

    if (staged) {
        // Copy next to the destination (same filesystem) and replace it only
        // once the new copy is complete.
        QTemporaryFile tmp(destPath + QLatin1String(".XXXXXX.part"));
        tmp.setAutoRemove(false);
        if (!tmp.open())
            return tmp.errorString();
        tmpPath = tmp.fileName();
        tmp.close();
        finalDest = tmpPath;
    }

    QFile src(srcPath);
    if (!src.open(QIODevice::ReadOnly)) {
        if (staged) QFile::remove(tmpPath);
        return src.errorString();
    }

    QFile dst(finalDest);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        src.close();
        if (staged) QFile::remove(tmpPath);
        return dst.errorString();
    }

    // Copy in chunks so huge files never sit fully in memory and
    // Cancel takes effect mid-file, not only between files.
    char buf[256 * 1024];
    while (!src.atEnd()) {
        if (m_cancel.load()) {
            dst.close();
            QFile::remove(finalDest);
            return tr("Cancelled.");
        }
        qint64 n = src.read(buf, sizeof(buf));
        if (n < 0) {
            // Report the read failure against the source, not the destination.
            dst.close();
            QFile::remove(finalDest);
            return tr("Failed to read %1: %2").arg(srcPath, src.errorString());
        }
        if (dst.write(buf, n) != n) {
            dst.close();
            QFile::remove(finalDest);
            return dst.errorString();
        }
    }
    src.close();

    dst.setPermissions(src.permissions());
    dst.close();

    // Preserve the modification time (permissions alone lose it).
    QDateTime modified = QFileInfo(srcPath).lastModified();
    if (modified.isValid()) {
        QDateTime epoch = QDateTime::fromSecsSinceEpoch(0);
        timespec times[2] = {};  // [0] atime, [1] mtime
        qint64 secs = epoch.secsTo(modified);
        times[1].tv_sec = secs;
        times[1].tv_nsec = (modified.toMSecsSinceEpoch() - secs * 1000) * 1000000;
        utimensat(AT_FDCWD, QFile::encodeName(finalDest).constData(), times, 0);
    }

    if (staged) {
        QFileInfo dInfo(destPath);
        if (dInfo.isDir()) {
            if (!QDir(destPath).removeRecursively()) {
                QFile::remove(tmpPath);
                return tr("Cannot replace folder %1 with a file.").arg(destPath);
            }
        } else if (QFileInfo::exists(destPath) && !QFile::remove(destPath)) {
            QFile::remove(tmpPath);
            return tr("Cannot replace %1: %2").arg(destPath, dInfo.isWritable()
                ? tr("The file may be in use or locked by another process.")
                : tr("No write permission for this item."));
        }
        if (!QFile::rename(tmpPath, destPath)) {
            QFile::remove(tmpPath);
            return tr("Cannot finalize copy to %1.").arg(destPath);
        }
    }
    return QString();
}
