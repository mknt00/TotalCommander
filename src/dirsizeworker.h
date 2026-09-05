#ifndef DIRSIZEWORKER_H
#define DIRSIZEWORKER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QHash>
#include <QAtomicInt>

// Computes recursive sizes of directories on a background thread.
class DirSizeWorker : public QObject
{
    Q_OBJECT
public:
    QStringList dirs;
    QHash<QString, qint64> results;
    // Points at a QAtomicInt owned by PanelWidget: the worker can be deleted
    // while a destructor is waiting on the thread, so the stop flag must
    // outlive it.
    QAtomicInt *stopFlag = nullptr;

public slots:
    void run();

signals:
    void dirDone(const QString &dir, qint64 size);
    void dirProgress(int done, int total);
    void finished();

private:
    qint64 computeSize(const QString &dir);
};

#endif // DIRSIZEWORKER_H
