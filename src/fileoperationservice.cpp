#include "fileoperationservice.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QProgressDialog>
#include <QApplication>

FileOperationService::FileOperationService(QObject *parent) : QObject(parent)
{
}

QString FileOperationService::formatSize(qint64 bytes)
{
    if (bytes >= 1024LL * 1024 * 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024 * 1024 * 1024), 'f', 2) + " TB";
    if (bytes >= 1024 * 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024 * 1024), 'f', 1) + " GB";
    if (bytes >= 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024), 'f', 1) + " MB";
    if (bytes >= 1024)
        return QString::number(bytes / 1024.0, 'f', 1) + " KB";
    return QString::number(bytes) + " B";
}

int FileOperationService::countFiles(const QStringList &paths)
{
    int total = 0;
    for (const QString &p : paths) {
        QFileInfo fi(p);
        if (fi.isDir()) {
            QDir d(p);
            for (const QFileInfo &entry : d.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
                total += entry.isDir() ? countFiles({entry.absoluteFilePath()}) : 1;
            }
        } else {
            total++;
        }
    }
    return total;
}

bool FileOperationService::confirmOverwrite(const QString &destPath, QWidget *parent)
{
    QFileInfo fi(destPath);
    QMessageBox::StandardButton answer = QMessageBox::question(
        parent, tr("Overwrite"),
        tr("\"%1\" already exists. Overwrite?").arg(fi.fileName()),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
    if (answer == QMessageBox::Cancel) return false; // signal cancel
    return answer == QMessageBox::Yes;
}

int FileOperationService::copyFiles(const QStringList &sources, const QString &destDir, QWidget *parent)
{
    int totalFiles = countFiles(sources);
    QProgressDialog progress(tr("Copying files..."), tr("Cancel"), 0, totalFiles, parent);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);

    bool cancelled = false;
    int done = 0;
    int success = 0;

    for (const QString &srcPath : sources) {
        if (cancelled) break;
        QFileInfo fi(srcPath);
        QString destPath = QDir(destDir).absoluteFilePath(fi.fileName());

        // Same-dir guard
        if (QFileInfo(destPath).canonicalFilePath() == fi.canonicalFilePath())
            continue;

        // Overwrite check
        if (QFileInfo::exists(destPath)) {
            if (!confirmOverwrite(destPath, parent)) {
                if (progress.wasCanceled()) { cancelled = true; break; }
                continue;
            }
            QFileInfo dInfo(destPath);
            if (dInfo.isDir()) QDir(destPath).removeRecursively();
            else QFile::remove(destPath);
        }

        if (fi.isDir()) {
            QDir().mkpath(destPath);
            if (copyDirRecursive(srcPath, destPath, done, totalFiles, &progress, cancelled))
                success++;
        } else {
            if (QFile::copy(srcPath, destPath)) success++;
            done++;
            progress.setValue(done);
            QApplication::processEvents();
        }
    }
    progress.close();
    return cancelled ? -1 : success;
}

bool FileOperationService::copyDirRecursive(const QString &src, const QString &dst,
                                             int &done, int total, QProgressDialog *dlg, bool &cancelled)
{
    if (cancelled) return false;
    QDir srcDir(src);
    QDir dstDir(dst);
    bool allOk = true;
    for (const QString &entry : srcDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (cancelled) return false;
        QString srcE = srcDir.absoluteFilePath(entry);
        QString dstE = dstDir.absoluteFilePath(entry);
        if (QFileInfo(srcE).isDir()) {
            QDir().mkpath(dstE);
            if (!copyDirRecursive(srcE, dstE, done, total, dlg, cancelled)) allOk = false;
        } else {
            if (!QFile::copy(srcE, dstE)) allOk = false;
            done++;
            if (dlg) {
                dlg->setValue(done);
                QApplication::processEvents();
                if (dlg->wasCanceled()) cancelled = true;
            }
        }
    }
    return allOk;
}

int FileOperationService::moveFiles(const QStringList &sources, const QString &destDir, QWidget *parent)
{
    int totalFiles = countFiles(sources);
    QProgressDialog progress(tr("Moving files..."), tr("Cancel"), 0, totalFiles, parent);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(300);

    bool cancelled = false;
    int done = 0;
    int success = 0;

    for (const QString &srcPath : sources) {
        if (cancelled) break;
        QFileInfo fi(srcPath);
        QString destPath = QDir(destDir).absoluteFilePath(fi.fileName());

        // Same-dir guard
        if (QFileInfo(destPath).canonicalFilePath() == fi.canonicalFilePath())
            continue;

        // Overwrite check
        if (QFileInfo::exists(destPath)) {
            if (!confirmOverwrite(destPath, parent)) {
                if (progress.wasCanceled()) { cancelled = true; break; }
                continue;
            }
            QFileInfo dInfo(destPath);
            if (dInfo.isDir()) QDir(destPath).removeRecursively();
            else QFile::remove(destPath);
        }

        bool ok = false;
        if (fi.isDir()) {
            QDir().mkpath(destPath);
            ok = copyDirRecursive(srcPath, destPath, done, totalFiles, &progress, cancelled);
            if (ok) QFile::moveToTrash(srcPath);
            if (ok && QDir(srcPath).exists()) QDir(srcPath).removeRecursively();
        } else {
            // Try rename first (fast, same fs), fall back to copy+trash
            if (QFile::rename(srcPath, destPath)) { ok = true; }
            else if (QFile::copy(srcPath, destPath)) { ok = true; QFile::moveToTrash(srcPath); }
            done++;
            progress.setValue(done);
            QApplication::processEvents();
        }
        if (ok) success++;
    }
    progress.close();
    return cancelled ? -1 : success;
}

int FileOperationService::deleteFiles(const QStringList &paths, QWidget *parent)
{
    int failed = 0;
    for (const QString &path : paths) {
        QFileInfo fi(path);
        if (QFile::moveToTrash(path)) continue;
        // Fallback: permanent delete
        bool ok = fi.isDir() ? QDir(path).removeRecursively() : QFile::remove(path);
        if (!ok) {
            failed++;
            emit operationFailed(path, tr("Permission denied or file in use."));
        }
    }
    return failed;
}

bool FileOperationService::rename(const QString &oldPath, const QString &newPath, QWidget *parent)
{
    Q_UNUSED(parent);
    return QFile::rename(oldPath, newPath);
}

bool FileOperationService::createDirectory(const QString &path, QWidget *parent)
{
    QDir dir;
    if (dir.mkdir(path)) return true;
    // Report why it failed
    QString reason;
    if (dir.exists(path)) reason = tr("A file or directory with this name already exists.");
    else if (!QFileInfo(path).isWritable()) reason = tr("No write permission in this directory.");
    else reason = tr("Unknown error (permission denied or invalid name).");
    QMessageBox::warning(parent, tr("Create Directory"), tr("Failed to create directory.\n%1").arg(reason));
    return false;
}

void FileOperationService::reportError(const QString &path, const QString &error, QWidget *parent)
{
    QMessageBox::warning(parent, tr("Error"), tr("Failed: %1\n%2").arg(path, error));
}
