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