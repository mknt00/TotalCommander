#ifndef PLUGINMANAGER_H
#define PLUGINMANAGER_H

#include <QObject>
#include <QPluginLoader>
#include <QDir>
#include <QMap>
#include <QList>

class QObject;

class PluginManager : public QObject
{
    Q_OBJECT

public:
    explicit PluginManager(QObject *parent = nullptr);
    ~PluginManager();

    bool loadPlugin(const QString &pluginPath);
    bool unloadPlugin(const QString &pluginPath);
    bool loadPluginsFromDirectory(const QString &directory);
    QObject *getPlugin(const QString &pluginName) const;
    QStringList getLoadedPluginNames() const;
    bool registerPlugin(const QString &name, QObject *plugin);
    bool unregisterPlugin(const QString &name);

private:
    QMap<QString, QObject*> m_loadedPlugins;
    QMap<QString, QPluginLoader*> m_pluginLoaders;
};

#endif // PLUGINMANAGER_H