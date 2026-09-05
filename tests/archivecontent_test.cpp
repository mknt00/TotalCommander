// Unit tests for ArchiveContent — listing and selective extraction.
#include <QtTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QProcess>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <quazip.h>
#include <quazipfile.h>
#include <quazipnewinfo.h>

#include "archivecontent.h"

class ArchiveContentTest : public QObject
{
    Q_OBJECT

private slots:
    void zipListAndExtract();
    void tarListAndExtract();
    void tarGzListAndExtract();
    void sevenZipListAndExtract();
    void rarListAndExtract();
    void previewExtractsToTemp();
    void detectsFormats();

private:
    // Creates <dir>/test.zip with a.txt and dir/b.txt inside.
    static QString makeTestZip(const QString &dir);
    // Creates <dir>/test.tar with the same layout (system tar).
    static QString makeTestTar(const QString &dir, const QString &name, bool withGzip);
    static QList<ArchiveEntry> listArchive(const QString &path, QString *error, bool *ok);
    static bool extractArchive(const QString &path, const QStringList &entries,
                               const QString &destDir, QString *error, bool *ok);
    static QByteArray readFile(const QString &path);
};

QByteArray ArchiveContentTest::readFile(const QString &path)
{
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    return f.readAll();
}

QString ArchiveContentTest::makeTestZip(const QString &dir)
{
    const QString zipPath = QDir(dir).absoluteFilePath("test.zip");
    QuaZip zip(zipPath);
    if (!zip.open(QuaZip::mdCreate))
        return QString();
    zip.setFileNameCodec("UTF-8");
    auto add = [&zip](const QString &name, const QByteArray &content) {
        QuaZipFile f(&zip);
        QuaZipNewInfo info(name);
        info.dateTime = QDateTime::currentDateTime();
        if (!f.open(QIODevice::WriteOnly, info))
            return false;
        f.write(content);
        f.close();
        return true;
    };
    if (!add("a.txt", "alpha") || !add("dir/b.txt", "bravo inside"))
        return QString();
    zip.close();
    return zipPath;
}

QString ArchiveContentTest::makeTestTar(const QString &dir, const QString &name, bool withGzip)
{
    // Build a source tree, then tar it.
    QDir src(dir + "/tar-src");
    src.removeRecursively();
    QDir().mkpath(dir + "/tar-src/sub");
    {
        QFile f(dir + "/tar-src/a.txt");
        f.open(QIODevice::WriteOnly);
        f.write("alpha");
    }
    {
        QFile f(dir + "/tar-src/sub/b.txt");
        f.open(QIODevice::WriteOnly);
        f.write("bravo inside");
    }
    const QString tarPath = QDir(dir).absoluteFilePath(name);
    QProcess::execute("rm", {"-f", tarPath});
    QStringList args;
    if (withGzip) args << "-czf"; else args << "-cf";
    args << tarPath << "-C" << dir << "tar-src";
    if (QProcess::execute("tar", args) != 0)
        return QString();
    return tarPath;
}

QList<ArchiveEntry> ArchiveContentTest::listArchive(const QString &path, QString *error, bool *ok)
{
    ArchiveContent content;
    content.setArchive(path);
    QList<ArchiveEntry> entries;
    QString err;
    QSignalSpy spy(&content, &ArchiveContent::listed);
    content.load();
    *ok = (spy.count() == 1);
    if (!*ok) return entries;
    entries = spy.at(0).at(0).value<QList<ArchiveEntry>>();
    err = spy.at(0).at(1).toString();
    if (error) *error = err;
    return entries;
}

bool ArchiveContentTest::extractArchive(const QString &path, const QStringList &entries,
                                        const QString &destDir, QString *error, bool *ok)
{
    ArchiveContent content;
    content.setArchive(path);
    QSignalSpy spy(&content, &ArchiveContent::extractFinished);
    content.extract(entries, destDir, true);
    *ok = (spy.count() == 1);
    if (!*ok) return false;
    if (error) *error = spy.at(0).at(2).toString();
    return spy.at(0).at(0).toBool();
}

void ArchiveContentTest::detectsFormats()
{
    QCOMPARE(ArchiveContent::detectFormat("x.zip"), ArchiveContent::Zip);
    QCOMPARE(ArchiveContent::detectFormat("x.tar"), ArchiveContent::Tar);
    QCOMPARE(ArchiveContent::detectFormat("x.tgz"), ArchiveContent::Tar);
    QCOMPARE(ArchiveContent::detectFormat("x.tar.gz"), ArchiveContent::Tar);
    QCOMPARE(ArchiveContent::detectFormat("x.7z"), ArchiveContent::SevenZip);
    QCOMPARE(ArchiveContent::detectFormat("x.rar"), ArchiveContent::Rar);
    QCOMPARE(ArchiveContent::detectFormat("x.txt"), ArchiveContent::Unknown);
    QVERIFY(ArchiveContent::isArchiveFile("x.zip"));
    QVERIFY(!ArchiveContent::isArchiveFile("x.txt"));
}

void ArchiveContentTest::zipListAndExtract()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString zipPath = makeTestZip(dir.path());
    QVERIFY(!zipPath.isEmpty());

    QString error;
    bool ok = false;
    const QList<ArchiveEntry> entries = listArchive(zipPath, &error, &ok);
    QVERIFY(ok);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    // a.txt, dir/b.txt, plus the synthesized implicit "dir" entry
    QCOMPARE(entries.size(), 3);

    bool sawDir = false, sawFile = false;
    for (const ArchiveEntry &e : entries) {
        if (e.path == "dir") { QVERIFY(e.isDir); sawDir = true; }
        if (e.path == "dir/b.txt") { QVERIFY(!e.isDir); QCOMPARE(e.size, qint64(12)); sawFile = true; }
    }
    QVERIFY(sawDir && sawFile);

    // Selective extraction: only the "dir" folder lands in the destination.
    const QString dest = dir.path() + "/out-zip";
    QString err2;
    QVERIFY(extractArchive(zipPath, {"dir/"}, dest, &err2, &ok));
    QVERIFY(QFile::exists(dest + "/dir/b.txt"));
    QCOMPARE(readFile(dest + "/dir/b.txt"), QByteArray("bravo inside"));
    QVERIFY(!QFile::exists(dest + "/a.txt"));
}

void ArchiveContentTest::tarListAndExtract()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString tarPath = makeTestTar(dir.path(), "test.tar", false);
    QVERIFY(!tarPath.isEmpty());

    QString error;
    bool ok = false;
    const QList<ArchiveEntry> entries = listArchive(tarPath, &error, &ok);
    QVERIFY(ok);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(entries.size() >= 3);  // dir, a.txt, dir/b.txt

    const QString dest = dir.path() + "/out-tar";
    QString err2;
    QVERIFY(extractArchive(tarPath, {"tar-src/a.txt"}, dest, &err2, &ok));
    QVERIFY(QFile::exists(dest + "/tar-src/a.txt"));
    QCOMPARE(readFile(dest + "/tar-src/a.txt"), QByteArray("alpha"));
    QVERIFY(!QFile::exists(dest + "/tar-src/sub/b.txt"));
}

void ArchiveContentTest::tarGzListAndExtract()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString tgzPath = makeTestTar(dir.path(), "test.tar.gz", true);
    QVERIFY(!tgzPath.isEmpty());

    QString error;
    bool ok = false;
    const QList<ArchiveEntry> entries = listArchive(tgzPath, &error, &ok);
    QVERIFY(ok);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(entries.size() >= 3);

    const QString dest = dir.path() + "/out-tgz";
    QString err2;
    QVERIFY(extractArchive(tgzPath, {"tar-src"}, dest, &err2, &ok));
    QVERIFY(QFile::exists(dest + "/tar-src/sub/b.txt"));
}

void ArchiveContentTest::sevenZipListAndExtract()
{
    if (QStandardPaths::findExecutable("7z").isEmpty())
        QSKIP("7z not installed");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir().mkpath(dir.path() + "/7-src/sub");
    {
        QFile f(dir.path() + "/7-src/a.txt");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("alpha");
    }
    {
        QFile f(dir.path() + "/7-src/sub/b.txt");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("bravo inside");
    }
    const QString archivePath = dir.path() + "/test.7z";
    QCOMPARE(QProcess::execute("7z", {"a", archivePath, "-bso0", dir.path() + "/7-src"}), 0);

    QString error;
    bool ok = false;
    const QList<ArchiveEntry> entries = listArchive(archivePath, &error, &ok);
    QVERIFY(ok);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(entries.size() >= 3);

    const QString dest = dir.path() + "/out-7z";
    QString err2;
    QVERIFY(extractArchive(archivePath, {"7-src/sub"}, dest, &err2, &ok));
    QVERIFY(QFile::exists(dest + "/7-src/sub/b.txt"));
    QVERIFY(!QFile::exists(dest + "/7-src/a.txt"));
}

void ArchiveContentTest::rarListAndExtract()
{
    if (QStandardPaths::findExecutable("unrar").isEmpty()
        || QStandardPaths::findExecutable("rar").isEmpty())
        QSKIP("rar/unrar not installed");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir().mkpath(dir.path() + "/r-src/sub");
    {
        QFile f(dir.path() + "/r-src/a.txt");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("alpha");
    }
    {
        QFile f(dir.path() + "/r-src/sub/b.txt");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("bravo inside");
    }
    const QString archivePath = dir.path() + "/test.rar";
    QCOMPARE(QProcess::execute("rar", {"a", "-ep", archivePath, dir.path() + "/r-src/a.txt",
                                       dir.path() + "/r-src/sub/b.txt"}), 0);

    QString error;
    bool ok = false;
    const QList<ArchiveEntry> entries = listArchive(archivePath, &error, &ok);
    QVERIFY(ok);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(entries.size() >= 2);
}

void ArchiveContentTest::previewExtractsToTemp()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString zipPath = makeTestZip(dir.path());
    QVERIFY(!zipPath.isEmpty());

    ArchiveContent content;
    content.setArchive(zipPath);
    QString error;
    const QString temp = content.extractEntryToTemp("dir/b.txt", &error);
    QVERIFY2(!temp.isEmpty(), qPrintable(error));
    QCOMPARE(readFile(temp), QByteArray("bravo inside"));
    QVERIFY(temp.contains("archive-preview"));
}

QTEST_GUILESS_MAIN(ArchiveContentTest)
#include "archivecontent_test.moc"
