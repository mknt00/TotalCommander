#include "pluginmanager.h"
#include <QPluginLoader>
#include <QDir>
#include <QFileInfo>
#include <QDebug>

PluginManager::PluginManager(QObject *parent)
    : QObject(parent)
{
}

PluginManager::~PluginManager()
{
    for (auto it = m_pluginLoaders.begin(); it != m_pluginLoaders.end(); ++it) {
        if (it.value()) {
            it.value()->unload();
            delete it.value();
        }
    }
}

bool PluginManager::loadPlugin(const QString &pluginPath)
{
    QFileInfo fileInfo(pluginPath);
    if (!fileInfo.exists()) {
        return false;
    }

    QPluginLoader *loader = new QPluginLoader(pluginPath, this);
    QObject *plugin = loader->instance();

    if (plugin) {
        m_loadedPlugins[pluginPath] = plugin;
        m_pluginLoaders[pluginPath] = loader;
        return true;
    } else {
        delete loader;
        return false;
    }
}

bool PluginManager::unloadPlugin(const QString &pluginPath)
{
    auto it = m_pluginLoaders.find(pluginPath);
    if (it != m_pluginLoaders.end()) {
        it.value()->unload();
        delete it.value();
        m_pluginLoaders.erase(it);

        auto pluginIt = m_loadedPlugins.find(pluginPath);
        if (pluginIt != m_loadedPlugins.end()) {
            m_loadedPlugins.erase(pluginIt);
        }
        return true;
    }
    return false;
}

bool PluginManager::loadPluginsFromDirectory(const QString &directory)
{
    QDir dir(directory);
    if (!dir.exists()) {
        return false;
    }

    QStringList filters;
    filters << "*.so" << "*.dll" << "*.dylib";

    QStringList pluginFiles = dir.entryList(filters, QDir::Files);

    for (const QString &file : pluginFiles) {
        QString fullPath = dir.absoluteFilePath(file);
        if (!loadPlugin(fullPath)) {
            // Log error but continue with other plugins
            qDebug() << "Failed to load plugin:" << fullPath;
        }
    }

    return true;
}

QObject *PluginManager::getPlugin(const QString &pluginName) const
{
    auto it = m_loadedPlugins.find(pluginName);
    if (it != m_loadedPlugins.end()) {
        return it.value();
    }
    return nullptr;
}

QStringList PluginManager::getLoadedPluginNames() const
{
    return m_loadedPlugins.keys();
}

bool PluginManager::registerPlugin(const QString &name, QObject *plugin)
{
    if (plugin && !m_loadedPlugins.contains(name)) {
        m_loadedPlugins[name] = plugin;
        return true;
    }
    return false;
}

bool PluginManager::unregisterPlugin(const QString &name)
{
    auto it = m_loadedPlugins.find(name);
    if (it != m_loadedPlugins.end()) {
        m_loadedPlugins.erase(it);
        return true;
    }
    return false;
}