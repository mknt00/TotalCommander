#ifndef NETWORKMANAGER_H
#define NETWORKMANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <QFileInfo>
#include <QDir>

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
    QNetworkAccessManager *m_networkManager;
    QString m_host;
    int m_port;
    QString m_username;
    QString m_password;
    bool m_connected;
};

#endif // NETWORKMANAGER_H