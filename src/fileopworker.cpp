#include "fileopworker.h"
#include "fileoperationservice.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QEventLoop>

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
                if (!ok) // fallback: permanent delete
                    ok = fi.isDir() ? QDir(srcPath).removeRecursively() : QFile::remove(srcPath);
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
        if (QFileInfo(destPath).canonicalFilePath() == fi.canonicalFilePath())
            continue;

        // Overwrite confirmation (routed to the UI thread)
        if (QFileInfo::exists(destPath)) {
            askOverwrite(destPath);
            if (m_overwriteReply == 2) { cancelled = true; break; } // Cancel
            if (m_overwriteReply == 1) { done++; continue; }        // No → skip
            QFileInfo dInfo(destPath);                              // Yes → remove existing
            if (dInfo.isDir()) QDir(destPath).removeRecursively();
            else QFile::remove(destPath);
        }

        bool ok = false;
        if (fi.isDir()) {
            QDir().mkpath(destPath);
            ok = copyDirRecursive(srcPath, destPath, done, total);
            if (m_mode == Move && ok) {
                if (!QFile::moveToTrash(srcPath) && QDir(srcPath).exists()
                    && !QDir(srcPath).removeRecursively()) {
                    emit failure(srcPath,
                        tr("Copied, but the original could not be removed (permission denied)."));
                    ok = false;
                }
            }
        } else if (m_mode == Move) {
            if (QFile::rename(srcPath, destPath)) {
                ok = true;
            } else {
                QString err = copyChunked(srcPath, destPath);
                if (err.isEmpty()) {
                    ok = true;
                    if (!QFile::moveToTrash(srcPath)) QFile::remove(srcPath);
                } else {
                    failed++;
                    emit failure(srcPath, err);
                }
            }
            done++;
            reportProgress(done, total, srcPath);
        } else {
            QString err = copyChunked(srcPath, destPath);
            if (err.isEmpty()) {
                ok = true;
            } else {
                failed++;
                emit failure(srcPath, err);
            }
            done++;
            reportProgress(done, total, srcPath);
        }

        if (ok) success++;
    }

    emit finished(success, failed, cancelled);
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
        if (QFileInfo(srcE).isDir()) {
            QDir().mkpath(dstE);
            if (!copyDirRecursive(srcE, dstE, done, total)) allOk = false;
            } else {
                QString err = copyChunked(srcE, dstE);
                if (!err.isEmpty()) {
                    allOk = false;
                    emit failure(srcE, err);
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

QString FileOpWorker::copyChunked(const QString &srcPath, const QString &destPath)
{
    QFile src(srcPath);
    if (!src.open(QIODevice::ReadOnly))
        return src.errorString();

    QFile dst(destPath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        src.close();
        return dst.errorString();
    }

    // Copy in chunks so huge files never sit fully in memory and
    // Cancel takes effect mid-file, not only between files.
    char buf[256 * 1024];
    while (!src.atEnd()) {
        if (m_cancel.load()) {
            dst.remove();
            return tr("Cancelled.");
        }
        qint64 n = src.read(buf, sizeof(buf));
        if (n <= 0 || dst.write(buf, n) != n) {
            dst.remove();
            return dst.errorString();
        }
    }

    dst.setPermissions(src.permissions());
    return QString();
}
