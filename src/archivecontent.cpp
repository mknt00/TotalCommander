#include "archivecontent.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>
#include <QDateTime>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryFile>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QIODevice>
#include <QSet>
#include <QHash>
#include <quazip.h>
#include <quazipfile.h>

ArchiveContent::Format ArchiveContent::detectFormat(const QString &filePath)
{
    const QFileInfo fi(filePath);
    const QString ext = fi.suffix().toLower();
    const QString base = fi.completeBaseName().toLower();
    if (ext == "zip")
        return Zip;
    if (ext == "tar" || base.endsWith(".tar")
        || ext == "tgz" || ext == "tbz2" || ext == "txz")
        return Tar;
    if (ext == "7z")
        return SevenZip;
    if (ext == "rar")
        return Rar;
    return Unknown;
}

bool ArchiveContent::isArchiveFile(const QString &filePath)
{
    return detectFormat(filePath) != Unknown;
}

QString ArchiveContent::formatName(Format format)
{
    switch (format) {
    case Zip:      return QStringLiteral("ZIP");
    case Tar:      return QStringLiteral("TAR");
    case SevenZip: return QStringLiteral("7Z");
    case Rar:      return QStringLiteral("RAR");
    default:       return QStringLiteral("?");
    }
}

ArchiveContent::ArchiveContent(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<ArchiveEntry>("ArchiveEntry");
    qRegisterMetaType<QList<ArchiveEntry>>("QList<ArchiveEntry>");
}

void ArchiveContent::setArchive(const QString &filePath)
{
    m_filePath = filePath;
    m_format = detectFormat(filePath);
}

// --------------------------------------------------------------------------
// Listing
// --------------------------------------------------------------------------

// Some formats (ZIPs written without explicit directory entries) list only
// files; synthesize the intermediate directories so virtual navigation works.
static void normalizeEntries(QList<ArchiveEntry> &entries)
{
    QSet<QString> known;
    for (const ArchiveEntry &e : entries)
        known.insert(e.path);
    QList<ArchiveEntry> extra;
    for (const ArchiveEntry &e : entries) {
        QString path = e.path;
        int slash = path.lastIndexOf('/');
        while (slash > 0) {
            path = path.left(slash);
            if (!known.contains(path)) {
                known.insert(path);
                ArchiveEntry d;
                d.path = path;
                d.isDir = true;
                extra.append(d);
            }
            slash = path.lastIndexOf('/');
        }
    }
    entries.append(extra);
}


void ArchiveContent::load()
{
    QList<ArchiveEntry> entries;
    QString error;
    switch (m_format) {
    case Zip:      entries = listZip(&error); break;
    case Tar:      entries = listTar(&error); break;
    case SevenZip: entries = listSevenZip(&error); break;
    case Rar:      entries = listRar(&error); break;
    default:
        error = QObject::tr("Unsupported archive format.");
        break;
    }
    if (!error.isEmpty())
        entries.clear();
    normalizeEntries(entries);
    emit listed(entries, error);
}

QList<ArchiveEntry> ArchiveContent::listZip(QString *error)
{
    QList<ArchiveEntry> entries;
    QuaZip zip(m_filePath);
    if (!zip.open(QuaZip::mdUnzip)) {
        *error = QObject::tr("The archive may be corrupted or not a valid ZIP.");
        return entries;
    }
    // Same codec as creation: names round-trip as UTF-8.
    zip.setFileNameCodec("UTF-8");
    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        if (m_cancel.load()) break;
        QuaZipFileInfo64 info;
        if (!zip.getCurrentFileInfo(&info)) continue;
        QString name = info.name;
        bool isDir = name.endsWith('/');
        while (name.endsWith('/')) name.chop(1);
        if (name.isEmpty()) continue;
        ArchiveEntry e;
        e.path = name;
        e.isDir = isDir;
        e.size = isDir ? 0 : qint64(info.uncompressedSize);
        e.modified = info.dateTime;
        entries.append(e);
    }
    zip.close();
    return entries;
}

// `LC_ALL=C tar --numeric-owner --quoting-style=literal -tvf` gives stable,
// parseable lines: perms owner/group size date time path...
QList<ArchiveEntry> ArchiveContent::listTar(QString *error)
{
    QList<ArchiveEntry> entries;
    QProcess proc;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    proc.setProcessEnvironment(env);
    proc.start("tar", {"--numeric-owner", "--quoting-style=literal", "-tvf", m_filePath});
    if (!proc.waitForStarted(5000)) {
        *error = QObject::tr("Could not start \"%1\". Please make sure the tool is installed.")
                     .arg("tar");
        return entries;
    }
    while (proc.state() == QProcess::Running && !m_cancel.load())
        proc.waitForFinished(100);
    if (proc.exitCode() != 0) {
        *error = QObject::tr("Command \"tar\" failed (exit code %1). The archive may be corrupted.")
                     .arg(proc.exitCode());
        return entries;
    }
    const QStringList lines = QString::fromLocal8Bit(proc.readAllStandardOutput())
                                  .split('\n', Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        QStringList fields = line.split(' ', Qt::SkipEmptyParts);
        if (fields.size() < 6) continue;
        ArchiveEntry e;
        e.isDir = fields[0].startsWith('d');
        bool ok = false;
        e.size = fields[2].toLongLong(&ok);
        if (!ok) e.size = 0;
        e.modified = QDateTime::fromString(fields[3] + ' ' + fields[4],
                                           "yyyy-MM-dd HH:mm");
        // The path is everything after date and time; tar lists directories
        // with a trailing slash.
        QString path = fields.mid(5).join(' ');
        while (path.endsWith('/')) { path.chop(1); e.isDir = true; }
        if (path.isEmpty()) continue;
        e.path = path;
        entries.append(e);
    }
    return entries;
}

// 7z l -slt / unrar l -slt both emit key/value blocks per entry; the key
// spellings differ, so the parser is parameterized. Directories are marked
// by the dir key ("Type: Directory", "Folder = +") or, for 7z, by a leading
// "D" token in Attributes.
static QList<ArchiveEntry> parseSltBlocks(const QString &output,
                                          const QStringList &pathKeys,
                                          const QStringList &dirKeys,
                                          const QStringList &sizeKeys,
                                          const QStringList &dateKeys,
                                          const QString &attrKey)
{
    QList<ArchiveEntry> entries;
    QHash<QString, QString> block;
    auto flush = [&]() {
        QString path, dirValue, sizeValue, dateValue, attrValue;
        for (const QString &k : pathKeys)
            if (block.contains(k)) { path = block.value(k); break; }
        for (const QString &k : dirKeys)
            if (block.contains(k)) { dirValue = block.value(k); break; }
        for (const QString &k : sizeKeys)
            if (block.contains(k)) { sizeValue = block.value(k); break; }
        for (const QString &k : dateKeys)
            if (block.contains(k)) { dateValue = block.value(k); break; }
        if (!attrKey.isEmpty())
            attrValue = block.value(attrKey);
        block.clear();
        if (path.isEmpty())
            return;
        if (dirValue.isEmpty() && attrValue.isEmpty())
            return;  // summary block: no entry classification available
        const bool dirByKey = (dirValue == "+")
            || (dirValue.compare("directory", Qt::CaseInsensitive) == 0);
        const bool dirByAttr = !attrValue.isEmpty()
            && attrValue.split(' ', Qt::SkipEmptyParts).contains("D");
        ArchiveEntry e;
        e.path = path;
        e.isDir = dirByKey || dirByAttr;
        bool ok = false;
        e.size = sizeValue.toLongLong(&ok);
        if (!ok) e.size = 0;
        QString date = dateValue.left(19);  // chop fractional seconds
        e.modified = QDateTime::fromString(date, "yyyy-MM-dd HH:mm:ss");
        entries.append(e);
    };
    for (const QString &line : output.split('\n')) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) { flush(); continue; }
        QString key, value;
        int eq = trimmed.indexOf(" = ");
        int colon = trimmed.indexOf(": ");
        if (eq > 0) {
            key = trimmed.left(eq);
            value = trimmed.mid(eq + 3);
        } else if (colon > 0) {
            key = trimmed.left(colon);
            value = trimmed.mid(colon + 2);
        } else {
            continue;
        }
        block.insert(key, value);
    }
    flush();
    return entries;
}

QList<ArchiveEntry> ArchiveContent::listSevenZip(QString *error)
{
    QProcess proc;
    proc.start("7z", {"l", "-slt", m_filePath});
    if (!proc.waitForStarted(5000)) {
        *error = QObject::tr("Could not start \"%1\". Please make sure the tool is installed.")
                     .arg("7z");
        return {};
    }
    while (proc.state() == QProcess::Running && !m_cancel.load())
        proc.waitForFinished(100);
    if (proc.exitCode() != 0) {
        *error = QObject::tr("Command \"%1\" failed (exit code %2). The archive may be corrupted "
                             "or the tool is not installed.").arg("7z").arg(proc.exitCode());
        return {};
    }
    // 7z 23.x marks directories only via a "D" token in Attributes; older
    // versions also emit "Folder = +".
    return parseSltBlocks(QString::fromLocal8Bit(proc.readAllStandardOutput()),
                          {"Path"}, {"Folder"}, {"Size"}, {"Modified"}, "Attributes");
}

QList<ArchiveEntry> ArchiveContent::listRar(QString *error)
{
    QProcess proc;
    proc.start("unrar", {"l", "-slt", m_filePath});
    if (!proc.waitForStarted(5000)) {
        *error = QObject::tr("Could not start \"%1\". Please make sure the tool is installed.")
                     .arg("unrar");
        return {};
    }
    while (proc.state() == QProcess::Running && !m_cancel.load())
        proc.waitForFinished(100);
    if (proc.exitCode() != 0) {
        *error = QObject::tr("Command \"%1\" failed (exit code %2). The archive may be corrupted "
                             "or the tool is not installed.").arg("unrar").arg(proc.exitCode());
        return {};
    }
    // unrar marks directories with "Type: Directory"; sizes are " Size: ".
    return parseSltBlocks(QString::fromLocal8Bit(proc.readAllStandardOutput()),
                          {"Name"}, {"Type"}, {"Size"}, {"Modified"}, QString());
}

// --------------------------------------------------------------------------
// Extraction
// --------------------------------------------------------------------------

void ArchiveContent::extract(const QStringList &entryPaths, const QString &destDir,
                             bool overwrite)
{
    // Expand directory selections into the concrete file entries under them.
    QSet<QString> selected;
    for (QString sel : entryPaths) {
        while (sel.endsWith('/')) sel.chop(1);
        if (!sel.isEmpty()) selected.insert(sel);
    }

    QStringList filePaths;
    if (m_format == Zip || m_format == Tar) {
        // Listing again is cheap and keeps the selection semantics uniform.
        QString err;
        const QList<ArchiveEntry> all =
            (m_format == Zip) ? listZip(&err) : listTar(&err);
        for (const ArchiveEntry &e : all) {
            if (e.isDir) continue;
            bool match = selected.contains(e.path);
            if (!match) {
                for (const QString &sel : selected) {
                    if (e.path.startsWith(sel + '/')) { match = true; break; }
                }
            }
            if (match) filePaths.append(e.path);
        }
    } else {
        // 7z/unrar expand directory includes themselves; keep dirs and files.
        filePaths = entryPaths;
        for (QString &p : filePaths) {
            while (p.endsWith('/')) p.chop(1);
            while (p.startsWith('/')) p.remove(0, 1);
        }
    }

    if (filePaths.isEmpty()) {
        emit extractFinished(true, false, QString());
        return;
    }

    QDir().mkpath(destDir);
    QString error;
    bool cancelled = false;
    bool success = false;

    switch (m_format) {
    case Zip:
        success = extractZipEntries(filePaths, destDir, overwrite, &error, &cancelled);
        break;
    case Tar:
        success = extractTarEntries(filePaths, destDir, overwrite, &error, &cancelled);
        break;
    case SevenZip:
    case Rar:
        success = extractToolEntries((m_format == SevenZip) ? "7z" : "unrar",
                                     {}, filePaths, destDir, overwrite, &error, &cancelled);
        break;
    default:
        error = QObject::tr("Unsupported archive format.");
        break;
    }
    emit extractFinished(success, cancelled, error);
}

static bool isSafeEntryPath(const QString &relPath)
{
    if (relPath.startsWith('/') || relPath.startsWith('\\') || relPath.contains(':'))
        return false;
    const QStringList parts = relPath.split('/', Qt::SkipEmptyParts);
    for (const QString &part : parts)
        if (part == "..") return false;
    return true;
}

bool ArchiveContent::extractZipEntries(const QStringList &entryPaths, const QString &destDir,
                                       bool overwrite, QString *error, bool *cancelled)
{
    QSet<QString> wanted(entryPaths.begin(), entryPaths.end());
    QuaZip zip(m_filePath);
    if (!zip.open(QuaZip::mdUnzip)) {
        *error = QObject::tr("The archive may be corrupted or not a valid ZIP.");
        return false;
    }
    zip.setFileNameCodec("UTF-8");

    int done = 0;
    bool success = true;
    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        if (m_cancel.load()) { *cancelled = true; break; }
        if (!wanted.contains(zip.getCurrentFileName()))
            continue;
        QuaZipFileInfo64 info;
        if (!zip.getCurrentFileInfo(&info)) continue;
        QString name = info.name;
        while (name.endsWith('/')) name.chop(1);
        if (name.isEmpty() || !isSafeEntryPath(name)) {
            ++done;
            emit extractProgress(done, entryPaths.size(), name);
            continue;
        }
        const QString target = QDir(destDir).absoluteFilePath(name);
        QDir().mkpath(QFileInfo(target).absolutePath());
        if (QFileInfo::exists(target) && !overwrite) {
            ++done;
            emit extractProgress(done, entryPaths.size(), name);
            continue;
        }
        QuaZipFile srcFile(&zip);
        QFile dstFile(target);
        if (!srcFile.open(QIODevice::ReadOnly) || !dstFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            success = false;
            *error = QObject::tr("Could not write %1: %2").arg(target, dstFile.errorString());
            break;
        }
        char buf[256 * 1024];
        qint64 n;
        while ((n = srcFile.read(buf, sizeof(buf))) > 0) {
            if (dstFile.write(buf, n) != n) {
                success = false;
                *error = QObject::tr("Failed to write destination data: %1").arg(dstFile.errorString());
                break;
            }
        }
        if (n < 0) {
            success = false;
            *error = QObject::tr("The archive may be corrupted (entry %1).").arg(name);
        }
        srcFile.close();
        dstFile.close();
        if (!success) break;
        ++done;
        emit extractProgress(done, entryPaths.size(), name);
    }
    zip.close();
    return success;
}

// One tar run with a file list preserves structure and handles compression.
bool ArchiveContent::extractTarEntries(const QStringList &entryPaths, const QString &destDir,
                                       bool overwrite, QString *error, bool *cancelled)
{
    QTemporaryFile listFile;
    if (!listFile.open()) {
        *error = listFile.errorString();
        return false;
    }
    for (const QString &p : entryPaths)
        listFile.write((p + '\n').toUtf8());
    listFile.flush();

    QStringList args;
    args << "-x" << "-f" << m_filePath << "-C" << destDir
         << "--verbatim-files-from" << "-T" << listFile.fileName();
    if (!overwrite) args << "--skip-old-files";

    QProcess proc;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    proc.setProcessEnvironment(env);
    proc.start("tar", args);
    if (!proc.waitForStarted(5000)) {
        *error = QObject::tr("Could not start \"%1\". Please make sure the tool is installed.")
                     .arg("tar");
        return false;
    }
    while (proc.state() == QProcess::Running) {
        if (m_cancel.load()) {
            proc.kill();
            proc.waitForFinished(2000);
            *cancelled = true;
            return false;
        }
        proc.waitForFinished(100);
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        *error = QObject::tr("Command \"tar\" failed (exit code %1). The archive may be corrupted.")
                     .arg(proc.exitCode());
        return false;
    }
    emit extractProgress(entryPaths.size(), entryPaths.size(), QString());
    return true;
}

// 7z / unrar share a shape: `tool x archive dest paths...` with an
// overwrite-mode flag up front.
bool ArchiveContent::extractToolEntries(const QString &tool, const QStringList &toolArgs,
                                        const QStringList &entryPaths, const QString &destDir,
                                        bool overwrite, QString *error, bool *cancelled)
{
    Q_UNUSED(toolArgs);
    QStringList args;
    if (tool == "7z") {
        args << "x" << m_filePath << QStringLiteral("-o") + destDir
             << (overwrite ? "-aoa" : "-aos") << "-y" << "--";
    } else {
        args << "x" << (overwrite ? "-o+" : "-o-") << "-y" << m_filePath << destDir + "/";
    }
    args << entryPaths;

    QProcess proc;
    proc.start(tool, args);
    if (!proc.waitForStarted(5000)) {
        *error = QObject::tr("Could not start \"%1\". Please make sure the tool is installed.")
                     .arg(tool);
        return false;
    }
    while (proc.state() == QProcess::Running) {
        if (m_cancel.load()) {
            proc.kill();
            proc.waitForFinished(2000);
            *cancelled = true;
            return false;
        }
        proc.waitForFinished(100);
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        QString stderrOut = QString::fromLocal8Bit(proc.readAllStandardError()).simplified();
        *error = QObject::tr("Command \"%1\" failed (exit code %2). The archive may be corrupted "
                             "or the tool is not installed.").arg(tool).arg(proc.exitCode());
        if (!stderrOut.isEmpty())
            *error += "\n" + stderrOut.left(500);
        return false;
    }
    emit extractProgress(entryPaths.size(), entryPaths.size(), QString());
    return true;
}

// --------------------------------------------------------------------------
// Preview (single entry, synchronous)
// --------------------------------------------------------------------------

QString ArchiveContent::extractEntryToTemp(const QString &entryPath, QString *error)
{
    if (!isSafeEntryPath(entryPath)) {
        *error = QObject::tr("Skipping unsafe archive entry: %1").arg(entryPath);
        return QString();
    }

    // Previews live in the cache dir; they are removed lazily (older than a
    // week) so an open editor window never loses its file.
    const QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
                         + "/archive-preview";
    QDir().mkpath(base);
    // Purge stale previews (best effort).
    const QFileInfoList stale = QDir(base).entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot);
    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-7);
    for (const QFileInfo &fi : stale)
        if (fi.lastModified() < cutoff) QDir(fi.absoluteFilePath()).removeRecursively();

    QDir baseDir(base);
    QString dirName = QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss-zzz");
    if (!baseDir.mkdir(dirName)) {
        *error = QObject::tr("Failed to create preview directory.");
        return QString();
    }
    const QString tempDir = baseDir.absoluteFilePath(dirName);

    switch (m_format) {
    case Zip: {
        QuaZip zip(m_filePath);
        if (!zip.open(QuaZip::mdUnzip)) {
            *error = QObject::tr("The archive may be corrupted or not a valid ZIP.");
            return QString();
        }
        zip.setFileNameCodec("UTF-8");
        const QString wanted = entryPath;
        QString out;
        for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
            if (zip.getCurrentFileName() == wanted) {
                QuaZipFile srcFile(&zip);
                const QString target = QDir(tempDir).absoluteFilePath(
                    QFileInfo(wanted).fileName());
                QFile dstFile(target);
                if (!srcFile.open(QIODevice::ReadOnly)
                    || !dstFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    *error = QObject::tr("Failed to create preview directory.");
                    zip.close();
                    return QString();
                }
                char buf[256 * 1024];
                qint64 n;
                while ((n = srcFile.read(buf, sizeof(buf))) > 0)
                    dstFile.write(buf, n);
                dstFile.close();
                srcFile.close();
                out = target;
                break;
            }
        }
        zip.close();
        if (out.isEmpty())
            *error = QObject::tr("The archive may be corrupted (entry %1).").arg(entryPath);
        return out;
    }
    case Tar:
    case SevenZip:
    case Rar: {
        const QString tool = (m_format == Tar) ? "tar" : (m_format == SevenZip) ? "7z" : "unrar";
        QStringList args;
        if (m_format == Tar) {
            args << "-x" << "-f" << m_filePath << "-C" << tempDir << entryPath;
        } else if (m_format == SevenZip) {
            args << "x" << m_filePath << QStringLiteral("-o") + tempDir << "-y" << "--" << entryPath;
        } else {
            args << "x" << "-y" << m_filePath << tempDir + "/" << entryPath;
        }
        QProcess proc;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert("LC_ALL", "C");
        proc.setProcessEnvironment(env);
        proc.start(tool, args);
        if (!proc.waitForStarted(5000)) {
            *error = QObject::tr("Could not start \"%1\". Please make sure the tool is installed.")
                         .arg(tool);
            return QString();
        }
        if (!proc.waitForFinished(60000)) {
            proc.kill();
            proc.waitForFinished(2000);
            *error = QObject::tr("Command \"%1\" failed (exit code %2).").arg(tool).arg(-1);
            return QString();
        }
        if (proc.exitCode() != 0) {
            *error = QObject::tr("Command \"%1\" failed (exit code %2). The archive may be corrupted "
                                 "or the tool is not installed.").arg(tool).arg(proc.exitCode());
            return QString();
        }
        const QString target = QDir(tempDir).absoluteFilePath(entryPath);
        if (!QFileInfo::exists(target)) {
            // Some tools recreate the full relative path, some flatten it;
            // handle both.
            const QString flat = QDir(tempDir).absoluteFilePath(
                QFileInfo(entryPath).fileName());
            if (QFileInfo::exists(flat))
                return flat;
            *error = QObject::tr("The archive may be corrupted (entry %1).").arg(entryPath);
            return QString();
        }
        return target;
    }
    default:
        *error = QObject::tr("Unsupported archive format.");
        return QString();
    }
}
