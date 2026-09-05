#ifndef FILEOPERATIONSERVICE_H
#define FILEOPERATIONSERVICE_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QFileInfo>
#include <QList>

class QWidget;

// Records a single failed operation so the user can be told what/why.
struct FileOpFailure {
    QString path;
    QString reason;
};

class FileOperationService : public QObject
{
    Q_OBJECT

public:
    explicit FileOperationService(QObject *parent = nullptr);

    // Create directory
    bool createDirectory(const QString &path, QWidget *parent = nullptr);

    // Create an empty file, reporting the reason on failure
    bool createFile(const QString &path, QWidget *parent = nullptr);

    // Count total files in directories (for progress bar)
    static int countFiles(const QStringList &paths);

};

#endif // FILEOPERATIONSERVICE_H
