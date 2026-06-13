#ifndef FILESYSTEMMANAGER_H
#define FILESYSTEMMANAGER_H

#include <QObject>
#include <QFileInfo>
#include <QDir>

class FileSystemManager : public QObject
{
    Q_OBJECT

public:
    explicit FileSystemManager(QObject *parent = nullptr);
    ~FileSystemManager();

    bool copyFile(const QString &source, const QString &destination);
    bool moveFile(const QString &source, const QString &destination);
    bool deleteFile(const QString &source);
    bool copyDirectory(const QString &source, const QString &destination);
    bool createDirectory(const QString &path);
    bool isDirectory(const QString &path);
    bool exists(const QString &path);
    QStringList getDirectoryContents(const QString &path);

private:
    bool copyDirectoryRecursive(const QString &source, const QString &destination);
};

#endif // FILESYSTEMMANAGER_H