#include "dirsizeworker.h"

#include <QDir>
#include <QFileInfo>

void DirSizeWorker::run()
{
    for (const QString &dir : dirs) {
        if (!stopFlag || stopFlag->loadRelaxed()) break;
        results.insert(dir, computeSize(dir));
        emit dirDone(dir, results.value(dir));
        emit dirProgress(results.size(), dirs.size());
    }
    emit finished();
}

qint64 DirSizeWorker::computeSize(const QString &dir)
{
    qint64 total = 0;
    QDir d(dir);
    const QFileInfoList entries = d.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &fi : entries) {
        if (stopFlag && stopFlag->loadRelaxed()) return total;
        if (fi.isDir() && !fi.isSymLink()) {
            total += computeSize(fi.absoluteFilePath());
        } else if (fi.isFile()) {
            total += fi.size();
        }
    }
    return total;
}
