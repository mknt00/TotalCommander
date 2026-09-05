// Unit tests for FileOpWorker — the layer where bugs mean lost data.
// The worker's run() is executed on the calling thread; overwrite prompts are
// answered automatically via a direct signal connection.
#include <QtTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <unistd.h>

#include "fileopworker.h"

class FileOpWorkerTest : public QObject
{
    Q_OBJECT

private slots:
    void isInsideDir();
    void copyFiles();
    void moveFileSameFilesystem();
    void copyDirRecursiveWithSymlinkLoop();
    void refuseCopyIntoOwnSubtree();
    void trashFailureKeepsFile();
    void stagedOverwritePreservesDestination();
    void autoOverwriteReplacesContent();

private:
    static void writeFile(const QString &path, const QByteArray &content);
    static QByteArray readFile(const QString &path);
    // Connect the worker's overwrite prompt to an automatic reply.
    static void autoAnswerOverwrite(FileOpWorker &worker, int reply);
};

void FileOpWorkerTest::writeFile(const QString &path, const QByteArray &content)
{
    QFile f(path);
    QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Truncate), qPrintable(path));
    QCOMPARE(f.write(content), qint64(content.size()));
}

QByteArray FileOpWorkerTest::readFile(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    return f.readAll();
}

void FileOpWorkerTest::autoAnswerOverwrite(FileOpWorker &worker, int reply)
{
    QObject::connect(&worker, &FileOpWorker::overwriteRequested, &worker,
                     [&worker, reply](const QString &) {
                         worker.overwriteReply(reply);
                     });
}

void FileOpWorkerTest::isInsideDir()
{
    QVERIFY(FileOpWorker::isInsideDir("/a", "/a"));
    QVERIFY(FileOpWorker::isInsideDir("/a/b", "/a"));
    QVERIFY(FileOpWorker::isInsideDir("/a/b/c", "/a/b"));
    QVERIFY(!FileOpWorker::isInsideDir("/a", "/a/b"));
    QVERIFY(!FileOpWorker::isInsideDir("/ab", "/a"));   // prefix must align on '/'
    QVERIFY(!FileOpWorker::isInsideDir("", "/a"));
    QVERIFY(!FileOpWorker::isInsideDir("/a", ""));
}

void FileOpWorkerTest::copyFiles()
{
    QTemporaryDir srcDir, destDir;
    QVERIFY(srcDir.isValid() && destDir.isValid());
    writeFile(srcDir.filePath("a.txt"), "alpha");
    writeFile(srcDir.filePath("b.txt"), "beta");

    FileOpWorker worker;
    worker.setRequest(FileOpWorker::Copy, {srcDir.filePath("a.txt"), srcDir.filePath("b.txt")},
                      destDir.path());
    QSignalSpy failures(&worker, &FileOpWorker::failure);
    QSignalSpy finished(&worker, &FileOpWorker::finished);
    worker.run();

    QCOMPARE(finished.count(), 1);
    QCOMPARE(failures.count(), 0);
    QCOMPARE(readFile(destDir.filePath("a.txt")), QByteArray("alpha"));
    QCOMPARE(readFile(destDir.filePath("b.txt")), QByteArray("beta"));
    QVERIFY(QFile::exists(srcDir.filePath("a.txt")));  // copy keeps the source
}

void FileOpWorkerTest::moveFileSameFilesystem()
{
    QTemporaryDir srcDir, destDir;
    QVERIFY(srcDir.isValid() && destDir.isValid());
    writeFile(srcDir.filePath("m.txt"), "payload");

    FileOpWorker worker;
    worker.setRequest(FileOpWorker::Move, {srcDir.filePath("m.txt")}, destDir.path());
    QSignalSpy failures(&worker, &FileOpWorker::failure);
    QSignalSpy finished(&worker, &FileOpWorker::finished);
    worker.run();

    QCOMPARE(failures.count(), 0);
    QCOMPARE(readFile(destDir.filePath("m.txt")), QByteArray("payload"));
    // Same-filesystem move renames: the source is gone and NOT in the trash.
    QVERIFY(!QFile::exists(srcDir.filePath("m.txt")));
}

void FileOpWorkerTest::copyDirRecursiveWithSymlinkLoop()
{
    QTemporaryDir srcRoot, destDir;
    QVERIFY(srcRoot.isValid() && destDir.isValid());
    QDir tree(srcRoot.path());
    QVERIFY(tree.mkpath("nested"));
    writeFile(srcRoot.filePath("nested/inner.txt"), "inside");

    // A symlink pointing back at an ancestor used to recurse forever.
    QVERIFY(QFile::link(srcRoot.path(), srcRoot.filePath("nested/loop")));

    FileOpWorker worker;
    worker.setRequest(FileOpWorker::Copy, {srcRoot.filePath("nested")}, destDir.path());
    QSignalSpy finished(&worker, &FileOpWorker::finished);
    worker.run();  // must terminate on its own

    QCOMPARE(finished.count(), 1);
    QCOMPARE(readFile(destDir.filePath("nested/inner.txt")), QByteArray("inside"));
    // The link is recreated as a link, not followed into a copy of the tree.
    QFileInfo linkInfo(destDir.filePath("nested/loop"));
    QVERIFY(linkInfo.isSymLink());
}

void FileOpWorkerTest::refuseCopyIntoOwnSubtree()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QDir tree(root.path());
    QVERIFY(tree.mkpath("outer"));
    writeFile(root.filePath("outer/f.txt"), "x");

    FileOpWorker worker;
    // Copying "outer" into "outer/deep" would previously recurse until the
    // disk filled up.
    worker.setRequest(FileOpWorker::Copy, {root.filePath("outer")}, root.filePath("outer/deep"));
    QSignalSpy failures(&worker, &FileOpWorker::failure);
    QSignalSpy finished(&worker, &FileOpWorker::finished);
    worker.run();

    QCOMPARE(finished.count(), 1);
    QVERIFY(failures.count() >= 1);
    QVERIFY(QFile::exists(root.filePath("outer/f.txt")));
    QVERIFY(!QDir(root.filePath("outer/deep")).exists());
}

void FileOpWorkerTest::trashFailureKeepsFile()
{
    if (geteuid() == 0)
        QSKIP("Permissions cannot block root, test not deterministic");

    QTemporaryDir work;
    QVERIFY(work.isValid());
    QString path = work.filePath("precious.txt");
    writeFile(path, "keep me");

    // A read-only parent prevents moving the file to the trash.
    QFile::setPermissions(work.path(),
                          QFileDevice::ReadOwner | QFileDevice::ExeOwner);

    FileOpWorker worker;
    worker.setRequest(FileOpWorker::Delete, {path}, QString(), /*permanent=*/false);
    QSignalSpy failures(&worker, &FileOpWorker::failure);
    QSignalSpy finished(&worker, &FileOpWorker::finished);
    worker.run();

    QFile::setPermissions(work.path(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner);

    // The regression this guards against: a trash failure must never fall
    // back to a permanent delete.
    QVERIFY(QFile::exists(path));
    QCOMPARE(readFile(path), QByteArray("keep me"));
    QCOMPARE(failures.count(), 1);
    QCOMPARE(finished.count(), 1);
}

void FileOpWorkerTest::stagedOverwritePreservesDestination()
{
    if (geteuid() == 0)
        QSKIP("Permissions cannot block root, test not deterministic");

    QTemporaryDir srcDir, destDir;
    QVERIFY(srcDir.isValid() && destDir.isValid());
    writeFile(srcDir.filePath("new.txt"), "brand new data");
    QString dest = destDir.filePath("new.txt");
    writeFile(dest, "old data that must survive");

    // Make the destination directory read-only so the staged copy cannot
    // write its temp file — the copy fails, the old file must remain intact.
    QFile::setPermissions(destDir.path(),
                          QFileDevice::ReadOwner | QFileDevice::ExeOwner);

    FileOpWorker worker;
    autoAnswerOverwrite(worker, 0);  // answer "Yes" to the overwrite prompt
    worker.setRequest(FileOpWorker::Copy, {srcDir.filePath("new.txt")}, destDir.path());
    QSignalSpy failures(&worker, &FileOpWorker::failure);
    worker.run();

    QFile::setPermissions(destDir.path(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner
                              | QFileDevice::ExeOwner);

    QCOMPARE(readFile(dest), QByteArray("old data that must survive"));
    QVERIFY(failures.count() >= 1);
    // No temp files left behind.
    QCOMPARE(QDir(destDir.path()).entryList(QDir::Files), QStringList{"new.txt"});
}

void FileOpWorkerTest::autoOverwriteReplacesContent()
{
    QTemporaryDir srcDir, destDir;
    QVERIFY(srcDir.isValid() && destDir.isValid());
    writeFile(srcDir.filePath("f.txt"), "fresh");
    QString dest = destDir.filePath("f.txt");
    writeFile(dest, "stale");

    FileOpWorker worker;
    autoAnswerOverwrite(worker, 0);  // "Yes"
    worker.setRequest(FileOpWorker::Copy, {srcDir.filePath("f.txt")}, destDir.path());
    QSignalSpy failures(&worker, &FileOpWorker::failure);
    worker.run();

    QCOMPARE(failures.count(), 0);
    QCOMPARE(readFile(dest), QByteArray("fresh"));
}

QTEST_GUILESS_MAIN(FileOpWorkerTest)
#include "fileopworker_test.moc"
