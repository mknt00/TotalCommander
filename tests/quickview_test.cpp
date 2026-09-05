// Unit tests for QuickViewWidget mode auto-detection.
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QImage>
#include <QStandardPaths>

#include "quickviewwidget.h"

class QuickViewTest : public QObject
{
    Q_OBJECT

private slots:
    void textMode();
    void hexModeForBinary();
    void emptyAndMissing();
    void imageMode();
    void markdownMode();

private:
    static QString write(const QString &name, const QByteArray &data);
};

QString QuickViewTest::write(const QString &name, const QByteArray &data)
{
    const QString path = QDir(QDir::tempPath()).absoluteFilePath(name);
    QFile f(path);
    f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    f.write(data);
    return path;
}

void QuickViewTest::textMode()
{
    const QString p = write("qv-text.txt", "hello quick view\nline two\n");
    QuickViewWidget v(p);
    QCOMPARE(v.mode(), QuickViewWidget::Text);
    QCOMPARE(v.filePath(), p);
}

void QuickViewTest::hexModeForBinary()
{
    QByteArray bin;
    bin.append(char(0x89)); bin.append('P'); bin.append('N'); bin.append('G');
    bin.append(QByteArray(16, '\0'));   // 2+ NUL bytes → binary
    bin.append("payload");
    const QString p = write("qv-bin.dat", bin);
    QuickViewWidget v(p);
    QCOMPARE(v.mode(), QuickViewWidget::Hex);
}

void QuickViewTest::emptyAndMissing()
{
    const QString empty = write("qv-empty.txt", QByteArray());
    QuickViewWidget v1(empty);
    QCOMPARE(v1.mode(), QuickViewWidget::Empty);

    QuickViewWidget v2(QDir::tempPath() + "/qv-does-not-exist.txt");
    QCOMPARE(v2.mode(), QuickViewWidget::Empty);
}

void QuickViewTest::imageMode()
{
    QImage img(8, 8, QImage::Format_RGB32);
    img.fill(Qt::red);
    const QString p = QDir(QDir::tempPath()).absoluteFilePath("qv-img.png");
    QVERIFY(img.save(p));
    QuickViewWidget v(p);
    QCOMPARE(v.mode(), QuickViewWidget::Image);
}

void QuickViewTest::markdownMode()
{
    const QString p = write("qv-doc.md", "# Title\n\nsome **bold** text\n");
    QuickViewWidget v(p);
    QCOMPARE(v.mode(), QuickViewWidget::Markdown);
}

QTEST_MAIN(QuickViewTest)
#include "quickview_test.moc"
