#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QSettings>
#include <QString>
#include <QMap>

class SettingsManager : public QObject
{
    Q_OBJECT

public:
    explicit SettingsManager(QObject *parent = nullptr);
    ~SettingsManager();

    // General settings
    void setSetting(const QString &key, const QVariant &value);
    QVariant getSetting(const QString &key, const QVariant &defaultValue = QVariant()) const;
    void removeSetting(const QString &key);

    // Panel settings
    QString getLeftPanelPath() const;
    void setLeftPanelPath(const QString &path);
    QString getRightPanelPath() const;
    void setRightPanelPath(const QString &path);

    // Network settings
    QString getFTPHost() const;
    void setFTPHost(const QString &host);
    int getFTPPort() const;
    void setFTPPort(int port);
    QString getFTPUsername() const;
    void setFTPUsername(const QString &username);

    // UI settings
    bool getShowHiddenFiles() const;
    void setShowHiddenFiles(bool show);
    QString getCurrentLanguage() const;
    void setCurrentLanguage(const QString &language);

    // Save and load settings
    void saveSettings();
    void loadSettings();

private:
    QSettings *m_settings;
};

#endif // SETTINGSMANAGER_H