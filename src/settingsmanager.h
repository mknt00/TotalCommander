#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QSettings>
#include <QString>
#include <QMap>
#include <QColor>
#include <QVariant>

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

    // Font settings
    int getMenuFontSize() const;
    void setMenuFontSize(int size);
    bool getMenuFontBold() const;
    void setMenuFontBold(bool bold);

    int getToolbarFontSize() const;
    void setToolbarFontSize(int size);
    bool getToolbarFontBold() const;
    void setToolbarFontBold(bool bold);

    int getFileListFontSize() const;
    void setFileListFontSize(int size);
    bool getFileListFontBold() const;
    void setFileListFontBold(bool bold);

    // Monospace font settings (empty family = system default)
    QString getMonospaceFamily() const;
    void setMonospaceFamily(const QString &family);
    int getMonospaceFontSize() const;
    void setMonospaceFontSize(int size);

    // Color settings
    QColor getFileTypeColor(const QString &type) const;
    void setFileTypeColor(const QString &type, const QColor &color);
    QStringList getFileTypeKeys() const;
    QString getFileTypeDisplayName(const QString &type) const;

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