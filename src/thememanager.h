#ifndef THEMEMANAGER_H
#define THEMEMANAGER_H

#include <QObject>
#include <QString>
#include <QApplication>
#include <QStyleFactory>
#include <QSettings>

class ThemeManager : public QObject
{
    Q_OBJECT

public:
    enum Theme {
        WindowsLight,
        WindowsDark
    };
    Q_ENUM(Theme)

    static ThemeManager* instance();

    void setTheme(Theme theme);
    Theme currentTheme() const { return m_currentTheme; }
    bool isDark() const { return m_currentTheme == WindowsDark; }

    void loadSettings();
    void saveSettings();

    QString lightStyleSheet() const;
    QString darkStyleSheet() const;

signals:
    void themeChanged(Theme theme);

private:
    ThemeManager(QObject *parent = nullptr);
    ThemeManager(const ThemeManager&) = delete;
    ThemeManager& operator=(const ThemeManager&) = delete;

    Theme m_currentTheme;
};

#endif // THEMEMANAGER_H
