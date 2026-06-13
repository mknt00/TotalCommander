#include "filesystemmanager.h"
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

FileSystemManager::FileSystemManager(QObject *parent)
    : QObject(parent)
{
}

FileSystemManager::~FileSystemManager()
{
}

bool FileSystemManager::copyFile(const QString &source, const QString &destination)
{
    QFileInfo sourceInfo(source);
    if (!sourceInfo.exists() || !sourceInfo.isFile()) {
        return false;
    }

    QDir destinationDir = QFileInfo(destination).absoluteDir();
    if (!destinationDir.exists()) {
        if (!destinationDir.mkpath(".")) {
            return false;
        }
    }

    QFile file(source);
    return file.copy(destination);
}

bool FileSystemManager::moveFile(const QString &source, const QString &destination)
{
    QFileInfo sourceInfo(source);
    if (!sourceInfo.exists() || !sourceInfo.isFile()) {
        return false;
    }

    QDir destinationDir = QFileInfo(destination).absoluteDir();
    if (!destinationDir.exists()) {
        if (!destinationDir.mkpath(".")) {
            return false;
        }
    }

    QFile file(source);
    return file.rename(destination);
}

bool FileSystemManager::deleteFile(const QString &source)
{
    QFileInfo sourceInfo(source);
    if (!sourceInfo.exists()) {
        return false;
    }

    QFile file(source);
    return file.remove();
}

bool FileSystemManager::copyDirectory(const QString &source, const QString &destination)
{
    return copyDirectoryRecursive(source, destination);
}

bool FileSystemManager::copyDirectoryRecursive(const QString &source, const QString &destination)
{
    QDir sourceDir(source);
    if (!sourceDir.exists()) {
        return false;
    }

    QDir destinationDir(destination);
    if (!destinationDir.exists()) {
        if (!destinationDir.mkpath(".")) {
            return false;
        }
    }

    QStringList files = sourceDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);

    for (const QString &file : files) {
        QString srcPath = sourceDir.absoluteFilePath(file);
        QString destPath = destinationDir.absoluteFilePath(file);

        QFileInfo fileInfo(srcPath);
        if (fileInfo.isDir()) {
            if (!copyDirectoryRecursive(srcPath, destPath)) {
                return false;
            }
        } else {
            QFile srcFile(srcPath);
            QFile destFile(destPath);

            if (!srcFile.copy(destPath)) {
                return false;
            }
        }
    }

    return true;
}

bool FileSystemManager::createDirectory(const QString &path)
{
    QDir dir(path);
    return dir.mkpath(".");
}

bool FileSystemManager::isDirectory(const QString &path)
{
    QFileInfo info(path);
    return info.isDir();
}

bool FileSystemManager::exists(const QString &path)
{
    QFileInfo info(path);
    return info.exists();
}

QStringList FileSystemManager::getDirectoryContents(const QString &path)
{
    QDir dir(path);
    QStringList contents;
    QFileInfoList fileInfoList = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);

    for (const QFileInfo &info : fileInfoList) {
        contents << info.absoluteFilePath();
    }

    return contents;
}