#ifndef BOOKMARKMANAGER_H
#define BOOKMARKMANAGER_H

#include <QMenu>
#include <QAction>
#include <QSettings>
#include <QStringList>
#include <QMap>

class BookmarkManager : public QObject
{
    Q_OBJECT

public:
    BookmarkManager(QMenu *menu, QObject *parent = nullptr);
    void loadBookmarks();
    void saveBookmarks();
    void addBookmark(const QString &name, const QString &path);
    void removeBookmark(const QString &name);

signals:
    void bookmarkSelected(const QString &path);

private slots:
    void onBookmarkTriggered();

private:
    void rebuildMenu();

    QMenu *m_menu;
    QAction *m_addAction;
    QAction *m_removeAction;
    QMap<QString, QString> m_bookmarks; // name -> path
};

#endif // BOOKMARKMANAGER_H
