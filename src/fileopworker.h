#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>

/**
 * @brief Runs copy / move / delete in a background thread.
 *
 * Emits progress for the status bar, routes the "overwrite?" confirmation to
 * the UI thread via overwriteRequested/overwriteReply, and reports failures
 * item by item. Used together with a QThread (moveToThread pattern).
 */
class FileOpWorker : public QObject
{
    Q_OBJECT

public:
    enum Mode { Copy, Move, Delete };

    explicit FileOpWorker(QObject *parent = nullptr);

    void setRequest(Mode mode, const QStringList &sources, const QString &destDir,
                    bool permanent = false);

public slots:
    void run();
    void cancel();
    void overwriteReply(int reply); // 0 = Yes, 1 = No, 2 = Cancel

    // True when `child` equals `parent` or lives underneath it. Exposed for
    // unit tests of the self-copy guard.
    static bool isInsideDir(const QString &child, const QString &parent);

signals:
    void progress(int done, int total, const QString &currentFile);
    void overwriteRequested(const QString &destPath);
    void failure(const QString &path, const QString &reason);
    void finished(int successCount, int failedCount, bool cancelled);
    void overwriteReplySet();

private:
    bool copyDirRecursive(const QString &src, const QString &dst, int &done, int total);
    void askOverwrite(const QString &destPath);
    QString copyChunked(const QString &srcPath, const QString &destPath, bool staged = false);
    void reportProgress(int done, int total, const QString &cur);

    Mode m_mode;
    QStringList m_sources;
    QString m_destDir;
    bool m_permanent = false;
    std::atomic_bool m_cancel{false};
    int m_overwriteReply = -1;
    int m_lastProgressDone = 0;
};
