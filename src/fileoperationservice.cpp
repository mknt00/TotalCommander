#include "fileoperationservice.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QIODevice>

FileOperationService::FileOperationService(QObject *parent) : QObject(parent)
{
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

bool FileOperationService::createFile(const QString &path, QWidget *parent)
{
    if (QFileInfo::exists(path)) {
        QMessageBox::warning(parent, tr("New File"),
            tr("A file or directory with this name already exists."));
        return false;
    }
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.close();
        return true;
    }
    QString reason = f.errorString();
    if (reason.isEmpty()) {
        QFileInfo dir(QFileInfo(path).absolutePath());
        reason = dir.isWritable()
            ? tr("Unknown error.")
            : tr("No write permission in this directory.");
    }
    QMessageBox::warning(parent, tr("New File"),
        tr("Failed to create file.\n%1").arg(reason));
    return false;
}
