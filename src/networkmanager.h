#ifndef NETWORKMANAGER_H
#define NETWORKMANAGER_H

#include <QObject>

// Placeholder for a future FTP/SFTP backend. All operations currently fail;
// do not store credentials here until a real connection is implemented.
class NetworkManager : public QObject
{
    Q_OBJECT

public:
    explicit NetworkManager(QObject *parent = nullptr);
    ~NetworkManager();

    // FTP operations
    bool connectToFTP(const QString &host, int port, const QString &username, const QString &password);
    QStringList listDirectory(const QString &path);
    bool downloadFile(const QString &remotePath, const QString &localPath);
    bool uploadFile(const QString &localPath, const QString &remotePath);
    bool deleteFile(const QString &remotePath);
    bool createDirectory(const QString &remotePath);
    bool renameFile(const QString &oldName, const QString &newName);

    // SFTP operations (would be added later)
    bool connectToSFTP(const QString &host, int port, const QString &username, const QString &password);

private:
    bool m_connected;
};

#endif // NETWORKMANAGER_H
