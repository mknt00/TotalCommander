#include "settingsmanager.h"
#include <QSettings>
#include <QDir>
#include <QStandardPaths>

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
    , m_settings(nullptr)
{
    // Initialize settings with a proper organization and application name
    m_settings = new QSettings("TotalCommander", "TotalCommander", this);

    // Load settings from file
    loadSettings();
}

SettingsManager::~SettingsManager()
{
    // Save settings on destruction
    saveSettings();
}

void SettingsManager::setSetting(const QString &key, const QVariant &value)
{
    m_settings->setValue(key, value);
}

QVariant SettingsManager::getSetting(const QString &key, const QVariant &defaultValue) const
{
    return m_settings->value(key, defaultValue);
}

void SettingsManager::removeSetting(const QString &key)
{
    m_settings->remove(key);
}

// --- Panel paths ---

QString SettingsManager::getLeftPanelPath() const
{
    return m_settings->value("leftPanelPath", QDir::homePath()).toString();
}

void SettingsManager::setLeftPanelPath(const QString &path)
{
    m_settings->setValue("leftPanelPath", path);
}

QString SettingsManager::getRightPanelPath() const
{
    return m_settings->value("rightPanelPath", QDir::homePath()).toString();
}

void SettingsManager::setRightPanelPath(const QString &path)
{
    m_settings->setValue("rightPanelPath", path);
}

// --- Font settings ---

int SettingsManager::getMenuFontSize() const
{
    return m_settings->value("fonts/menuSize", 14).toInt();
}

void SettingsManager::setMenuFontSize(int size)
{
    m_settings->setValue("fonts/menuSize", size);
}

bool SettingsManager::getMenuFontBold() const
{
    return m_settings->value("fonts/menuBold", true).toBool();
}

void SettingsManager::setMenuFontBold(bool bold)
{
    m_settings->setValue("fonts/menuBold", bold);
}

int SettingsManager::getToolbarFontSize() const
{
    return m_settings->value("fonts/toolbarSize", 13).toInt();
}

void SettingsManager::setToolbarFontSize(int size)
{
    m_settings->setValue("fonts/toolbarSize", size);
}

bool SettingsManager::getToolbarFontBold() const
{
    return m_settings->value("fonts/toolbarBold", true).toBool();
}

void SettingsManager::setToolbarFontBold(bool bold)
{
    m_settings->setValue("fonts/toolbarBold", bold);
}

int SettingsManager::getFileListFontSize() const
{
    return m_settings->value("fonts/fileListSize", 14).toInt();
}

void SettingsManager::setFileListFontSize(int size)
{
    m_settings->setValue("fonts/fileListSize", size);
}

bool SettingsManager::getFileListFontBold() const
{
    return m_settings->value("fonts/fileListBold", false).toBool();
}

void SettingsManager::setFileListFontBold(bool bold)
{
    m_settings->setValue("fonts/fileListBold", bold);
}

QString SettingsManager::getMonospaceFamily() const
{
    return m_settings->value("fonts/monospaceFamily", QString()).toString();
}

void SettingsManager::setMonospaceFamily(const QString &family)
{
    m_settings->setValue("fonts/monospaceFamily", family);
}

int SettingsManager::getMonospaceFontSize() const
{
    return m_settings->value("fonts/monospaceSize", 10).toInt();
}

void SettingsManager::setMonospaceFontSize(int size)
{
    m_settings->setValue("fonts/monospaceSize", size);
}

// --- Color settings ---

QColor SettingsManager::getFileTypeColor(const QString &type) const
{
    QMap<QString, QColor> defaults;
    defaults["directory"]  = QColor(0, 80, 200);
    defaults["image"]      = QColor(200, 110, 0);
    defaults["document"]   = QColor(30, 155, 60);
    defaults["archive"]    = QColor(200, 20, 60);
    defaults["executable"] = QColor(130, 50, 180);
    defaults["audio"]      = QColor(200, 40, 0);
    defaults["video"]      = QColor(50, 160, 210);
    defaults["code"]       = QColor(0, 155, 60);
    defaults["file"]       = QColor(0, 0, 0);

    QVariant v = m_settings->value("colors/" + type);
    if (v.isValid()) return v.value<QColor>();
    return defaults.value(type, QColor(0, 0, 0));
}

void SettingsManager::setFileTypeColor(const QString &type, const QColor &color)
{
    m_settings->setValue("colors/" + type, color);
}

QStringList SettingsManager::getFileTypeKeys() const
{
    return {"directory", "image", "document", "archive", "executable",
            "audio", "video", "code", "file"};
}

QString SettingsManager::getFileTypeDisplayName(const QString &type) const
{
    static const QMap<QString, QString> names = {
        {"directory", "Directory"},
        {"image", "Image"},
        {"document", "Document"},
        {"archive", "Archive"},
        {"executable", "Executable"},
        {"audio", "Audio"},
        {"video", "Video"},
        {"code", "Code"},
        {"file", "File"}
    };
    return names.value(type, type);
}

QString SettingsManager::getFTPHost() const
{
    return m_settings->value("ftp/host", "").toString();
}

void SettingsManager::setFTPHost(const QString &host)
{
    m_settings->setValue("ftp/host", host);
}

int SettingsManager::getFTPPort() const
{
    return m_settings->value("ftp/port", 21).toInt();
}

void SettingsManager::setFTPPort(int port)
{
    m_settings->setValue("ftp/port", port);
}

QString SettingsManager::getFTPUsername() const
{
    return m_settings->value("ftp/username", "").toString();
}

void SettingsManager::setFTPUsername(const QString &username)
{
    m_settings->setValue("ftp/username", username);
}

bool SettingsManager::getShowHiddenFiles() const
{
    return m_settings->value("ui/showHiddenFiles", false).toBool();
}

void SettingsManager::setShowHiddenFiles(bool show)
{
    m_settings->setValue("ui/showHiddenFiles", show);
}

QString SettingsManager::getCurrentLanguage() const
{
    return m_settings->value("ui/language", "en").toString();
}

void SettingsManager::setCurrentLanguage(const QString &language)
{
    m_settings->setValue("ui/language", language);
}

void SettingsManager::saveSettings()
{
    m_settings->sync();
}

void SettingsManager::loadSettings()
{
    // Settings are automatically loaded when QSettings is created
    // This is a placeholder for any complex loading logic
}