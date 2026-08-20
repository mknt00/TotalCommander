#ifndef FILEOPERATIONSERVICE_H
#define FILEOPERATIONSERVICE_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QFileInfo>

class QProgressDialog;
class QWidget;

class FileOperationService : public QObject
{
    Q_OBJECT

public:
    explicit FileOperationService(QObject *parent = nullptr);

    // Copy files/dirs to destination directory
    // Returns number of successfully copied items, -1 if cancelled
    int copyFiles(const QStringList &sources, const QString &destDir,
                  QWidget *parent = nullptr);

    // Move files/dirs to destination directory (trash-aware)
    int moveFiles(const QStringList &sources, const QString &destDir,
                  QWidget *parent = nullptr);

    // Delete files/dirs (move to trash, fallback to permanent delete)
    int deleteFiles(const QStringList &paths, QWidget *parent = nullptr);

    // Rename a single file/dir
    bool rename(const QString &oldPath, const QString &newPath, QWidget *parent = nullptr);

    // Create directory
    bool createDirectory(const QString &path, QWidget *parent = nullptr);

    // Count total files in directories (for progress bar)
    static int countFiles(const QStringList &paths);

    // Format size for display
    static QString formatSize(qint64 bytes);

signals:
    void progressChanged(int current, int total, const QString &currentFile);
    void operationFailed(const QString &path, const QString &error);

private:
    bool copyDirRecursive(const QString &src, const QString &dst,
                          int &done, int total, QProgressDialog *dlg, bool &cancelled);
    bool confirmOverwrite(const QString &destPath, QWidget *parent);
    void reportError(const QString &path, const QString &error, QWidget *parent);
};

#endif // FILEOPERATIONSERVICE_H
