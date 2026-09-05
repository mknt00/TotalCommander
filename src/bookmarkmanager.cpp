#include "bookmarkmanager.h"
#include <QInputDialog>
#include <QMessageBox>
#include "inputdialog.h"

BookmarkManager::BookmarkManager(QMenu *menu, QObject *parent)
    : QObject(parent), m_menu(menu)
{
    m_addAction = menu->addAction(tr("Add Current Directory"));
    m_removeAction = menu->addAction(tr("Remove Bookmark..."));
    menu->addSeparator();

    connect(m_addAction, &QAction::triggered, [=]() {
        // This will be set by the caller
    });
    connect(m_removeAction, &QAction::triggered, [=]() {
        if (m_bookmarks.isEmpty()) return;
        bool ok;
        QString name = InputDialog::getItem(tr("Remove Bookmark"),
                                             tr("Select bookmark:"), m_bookmarks.keys(), 0, false, &ok, nullptr);
        if (ok && !name.isEmpty()) removeBookmark(name);
    });

    loadBookmarks();
}

void BookmarkManager::loadBookmarks()
{
    QSettings settings("TotalCommander", "TotalCommander");
    settings.beginGroup("bookmarks");
    const QStringList keys = settings.childKeys();
    for (const QString &key : keys) {
        m_bookmarks[key] = settings.value(key).toString();
    }
    settings.endGroup();
    rebuildMenu();
}

void BookmarkManager::saveBookmarks()
{
    QSettings settings("TotalCommander", "TotalCommander");
    // Replace only the bookmarks group — a bare clear() would wipe every
    // other setting stored in the shared file.
    settings.remove("bookmarks");
    settings.beginGroup("bookmarks");
    for (auto it = m_bookmarks.begin(); it != m_bookmarks.end(); ++it) {
        settings.setValue(it.key(), it.value());
    }
    settings.endGroup();
}

void BookmarkManager::addBookmark(const QString &name, const QString &path)
{
    m_bookmarks[name] = path;
    saveBookmarks();
    rebuildMenu();
}

void BookmarkManager::removeBookmark(const QString &name)
{
    m_bookmarks.remove(name);
    saveBookmarks();
    rebuildMenu();
}

void BookmarkManager::rebuildMenu()
{
    // Remove old bookmark actions (keep add/remove/separator at top)
    QList<QAction *> actions = m_menu->actions();
    // Find actions after the separator
    bool pastSeparator = false;
    for (QAction *action : actions) {
        if (pastSeparator) {
            m_menu->removeAction(action);
            delete action;
        }
        if (action == m_addAction) pastSeparator = false;
        if (action->isSeparator()) pastSeparator = true;
    }

    // Re-add bookmarks
    for (auto it = m_bookmarks.begin(); it != m_bookmarks.end(); ++it) {
        QAction *action = m_menu->addAction(it.key());
        action->setData(it.value());
        connect(action, &QAction::triggered, this, &BookmarkManager::onBookmarkTriggered);
    }
}

void BookmarkManager::onBookmarkTriggered()
{
    QAction *action = qobject_cast<QAction *>(sender());
    if (action) emit bookmarkSelected(action->data().toString());
}
