#include "networkmanager.h"
#include <QDebug>

// Placeholder implementation. FTP/SFTP transfer is not implemented yet —
// every method fails honestly instead of simulating success, because a fake
// "downloaded" empty file means real data loss for the user. Remove this
// file once a real FTP/SFTP backend (libssh/curl) replaces it.

NetworkManager::NetworkManager(QObject *parent)
    : QObject(parent)
    , m_connected(false)
{
}

NetworkManager::~NetworkManager()
{
}

bool NetworkManager::connectToFTP(const QString &host, int port, const QString &username, const QString &password)
{
    Q_UNUSED(host); Q_UNUSED(port); Q_UNUSED(username); Q_UNUSED(password);
    qWarning() << "NetworkManager: FTP is not implemented";
    m_connected = false;
    return false;
}

bool NetworkManager::connectToSFTP(const QString &host, int port, const QString &username, const QString &password)
{
    Q_UNUSED(host); Q_UNUSED(port); Q_UNUSED(username); Q_UNUSED(password);
    qWarning() << "NetworkManager: SFTP is not implemented";
    m_connected = false;
    return false;
}

QStringList NetworkManager::listDirectory(const QString &path)
{
    Q_UNUSED(path);
    return QStringList();
}

bool NetworkManager::downloadFile(const QString &remotePath, const QString &localPath)
{
    // Deliberately does nothing: creating a local file here would simulate a
    // successful download and destroy the local target's content.
    Q_UNUSED(remotePath); Q_UNUSED(localPath);
    return false;
}

bool NetworkManager::uploadFile(const QString &localPath, const QString &remotePath)
{
    Q_UNUSED(localPath); Q_UNUSED(remotePath);
    return false;
}

bool NetworkManager::deleteFile(const QString &remotePath)
{
    Q_UNUSED(remotePath);
    return false;
}

bool NetworkManager::createDirectory(const QString &remotePath)
{
    Q_UNUSED(remotePath);
    return false;
}

bool NetworkManager::renameFile(const QString &oldName, const QString &newName)
{
    Q_UNUSED(oldName); Q_UNUSED(newName);
    return false;
}
