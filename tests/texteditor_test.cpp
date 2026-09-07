#include <QtTest/QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QMenu>
#include <QPlainTextEdit>
#include "texteditorwindow.h"

#include <QStringDecoder>
#include <QStringEncoder>

class TextEditorTest : public QObject
{
    Q_OBJECT

private slots:
    void detectUtf8();
    void detectUtf8Bom();
    void detectUtf16Bom();
    void detectGb18030();
    void detectGb2312();
    void detectBig5();
    void detectLatin1Fallback();
    void decodeGb18030();
    void decodeRejectsInvalidUtf8();
    void bomForEncodings();
    void roundTripGb18030();
    void roundTripUtf8BomPreserved();
    void openGbFileShowsChinese();
    void encodingMenuSwitchesCodec();
    void saveKeepsGb18030();

private:
    static QByteArray encode(const QString &text, const char *codec);
    static QAction *findEncodingAction(const TextEditorWindow &editor, const QString &encodingId);
};

QByteArray TextEditorTest::encode(const QString &text, const char *codec)
{
    QStringEncoder enc(codec, QStringConverter::Flag::Stateless);
    return enc(text);
}

QAction *TextEditorTest::findEncodingAction(const TextEditorWindow &editor, const QString &encodingId)
{
    const auto menus = editor.findChildren<QMenu *>();
    for (QMenu *menu : menus) {
        const auto actions = menu->actions();
        for (QAction *a : actions) {
            if (a->data().toString() == encodingId)
                return a;
        }
    }
    return nullptr;
}

void TextEditorTest::detectUtf8()
{
    QByteArray data = "hello 世界\nsecond line";
    QCOMPARE(TextEditorWindow::detectEncoding(data), QStringLiteral("UTF-8"));
}

void TextEditorTest::detectUtf8Bom()
{
    QByteArray data;
    data += QByteArrayLiteral("\xEF\xBB\xBF");
    data += "hello";
    QByteArray bom;
    QCOMPARE(TextEditorWindow::detectEncoding(data, &bom), QStringLiteral("UTF-8"));
    QCOMPARE(bom, QByteArrayLiteral("\xEF\xBB\xBF"));
}

void TextEditorTest::detectUtf16Bom()
{
    QByteArray bom;
    QByteArray le;
    le += QByteArrayLiteral("\xFF\xFE");
    le += encode(QStringLiteral("hi"), "UTF-16LE");
    QCOMPARE(TextEditorWindow::detectEncoding(le, &bom), QStringLiteral("UTF-16LE"));
    QCOMPARE(bom, QByteArrayLiteral("\xFF\xFE"));

    QByteArray be;
    be += QByteArrayLiteral("\xFE\xFF");
    be += encode(QStringLiteral("hi"), "UTF-16BE");
    QCOMPARE(TextEditorWindow::detectEncoding(be, &bom), QStringLiteral("UTF-16BE"));
}

void TextEditorTest::detectGb18030()
{
    // "中文测试" in GB18030/GBK
    QByteArray data = QByteArray::fromHex("d6d0cec4b2e2cad4") + "\nmore";
    QCOMPARE(TextEditorWindow::detectEncoding(data), QStringLiteral("GB18030"));
}

void TextEditorTest::detectGb2312()
{
    // A typical Windows GBK file: ASCII header + Chinese body + CRLF endings
    QByteArray data = "version=1\r\nname=";
    data += QByteArray::fromHex("c3fbb3c6"); // 名称
    data += "\r\n";
    QCOMPARE(TextEditorWindow::detectEncoding(data), QStringLiteral("GB18030"));
}

void TextEditorTest::detectBig5()
{
    // Big5 byte pairs are structurally valid GB18030, so strict decoding
    // cannot tell the two apart and detection prefers GB18030. Big5 files
    // are handled through the explicit Encoding menu entry instead.
    QByteArray data = "title: " + encode(QStringLiteral("設定"), "Big5") + "\n";
    QCOMPARE(TextEditorWindow::detectEncoding(data), QStringLiteral("GB18030"));

    // Decoding with the explicitly selected codec must be correct.
    bool ok = false;
    QString text = TextEditorWindow::decodeWithEncoding(
        encode(QStringLiteral("設定"), "Big5"), QStringLiteral("Big5"), &ok);
    QVERIFY(ok);
    QCOMPARE(text, QStringLiteral("設定"));
}

void TextEditorTest::detectLatin1Fallback()
{
    // 0xE9 followed by a space is invalid UTF-8, GB18030 and Big5 -> Latin-1
    QByteArray data("caf\xE9 europa");
    QCOMPARE(TextEditorWindow::detectEncoding(data), QStringLiteral("ISO-8859-1"));
}

void TextEditorTest::decodeGb18030()
{
    QByteArray data = QByteArray::fromHex("d6d0cec4"); // 中文
    bool ok = true;
    QString text = TextEditorWindow::decodeWithEncoding(data, QStringLiteral("GB18030"), &ok);
    QVERIFY(ok);
    QCOMPARE(text, QStringLiteral("中文"));
}

void TextEditorTest::decodeRejectsInvalidUtf8()
{
    bool ok = true;
    TextEditorWindow::decodeWithEncoding(QByteArray::fromHex("ff"), QStringLiteral("UTF-8"), &ok);
    QVERIFY(!ok);
}

void TextEditorTest::bomForEncodings()
{
    QCOMPARE(TextEditorWindow::bomForEncoding(QStringLiteral("UTF-8")), QByteArray());
    QCOMPARE(TextEditorWindow::bomForEncoding(QStringLiteral("UTF-8-BOM")),
             QByteArrayLiteral("\xEF\xBB\xBF"));
    QCOMPARE(TextEditorWindow::bomForEncoding(QStringLiteral("UTF-16LE")),
             QByteArrayLiteral("\xFF\xFE"));
    QCOMPARE(TextEditorWindow::bomForEncoding(QStringLiteral("UTF-16BE")),
             QByteArrayLiteral("\xFE\xFF"));
}

void TextEditorTest::roundTripGb18030()
{
    const QString original = QStringLiteral("中文测试 line1\n第二行 ASCII 123\n");
    const QByteArray encoded = encode(original, "GB18030");
    QCOMPARE(TextEditorWindow::detectEncoding(encoded), QStringLiteral("GB18030"));

    bool ok = false;
    QString decoded = TextEditorWindow::decodeWithEncoding(encoded, QStringLiteral("GB18030"), &ok);
    QVERIFY(ok);
    QCOMPARE(decoded, original);
}

void TextEditorTest::roundTripUtf8BomPreserved()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString path = dir.filePath("bom.txt");

    QByteArray data = QByteArrayLiteral("\xEF\xBB\xBF") + QByteArray("content");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
    f.close();

    QByteArray bom;
    QCOMPARE(TextEditorWindow::detectEncoding(data, &bom), QStringLiteral("UTF-8"));
    QCOMPARE(bom, QByteArrayLiteral("\xEF\xBB\xBF"));
    // Decoding must strip the BOM from the visible text
    bool ok = false;
    QString text = TextEditorWindow::decodeWithEncoding(data, QStringLiteral("UTF-8"), &ok);
    QVERIFY(ok);
    QVERIFY(!text.startsWith(QChar(0xFEFF)));
    QCOMPARE(text, QStringLiteral("content"));
}

void TextEditorTest::openGbFileShowsChinese()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString path = dir.filePath("gbk.txt");

    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    const QString original = QStringLiteral("第一行中文内容\nsecond ASCII line\n再见\n");
    f.write(encode(original, "GB18030"));
    f.close();

    TextEditorWindow editor(path);
    QPlainTextEdit *textEdit = editor.findChild<QPlainTextEdit *>();
    QVERIFY(textEdit);
    QCOMPARE(textEdit->toPlainText(), original);
}

void TextEditorTest::encodingMenuSwitchesCodec()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString path = dir.filePath("gbk2.txt");

    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    const QString original = QStringLiteral("中文内容一行");
    f.write(encode(original, "GB18030"));
    f.close();

    TextEditorWindow editor(path);
    QPlainTextEdit *textEdit = editor.findChild<QPlainTextEdit *>();
    QVERIFY(textEdit);
    QCOMPARE(textEdit->toPlainText(), original);

    // Switching to UTF-8 must reload the file (mojibake now, not the Chinese text)
    QAction *utf8 = findEncodingAction(editor, QStringLiteral("UTF-8"));
    QVERIFY(utf8);
    QVERIFY(utf8->isEnabled());
    utf8->trigger();
    QVERIFY(textEdit->toPlainText() != original);
    QVERIFY(textEdit->toPlainText().contains(QChar(0xFFFD)));

    // Back to auto-detect restores the correct text
    const auto menus = editor.findChildren<QMenu *>();
    QAction *autoDetect = nullptr;
    for (QMenu *menu : menus) {
        for (QAction *a : menu->actions()) {
            if (a->text() == QLatin1String("&Auto Detect"))
                autoDetect = a;
        }
    }
    QVERIFY(autoDetect);
    QVERIFY(autoDetect->isCheckable());
    QVERIFY(!autoDetect->isChecked()); // explicit UTF-8 is active
    autoDetect->trigger();
    QCOMPARE(textEdit->toPlainText(), original);
}

void TextEditorTest::saveKeepsGb18030()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString path = dir.filePath("gbk3.txt");

    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    const QString original = QStringLiteral("原有中文内容\n");
    f.write(encode(original, "GB18030"));
    f.close();

    TextEditorWindow editor(path);
    QPlainTextEdit *textEdit = editor.findChild<QPlainTextEdit *>();
    QVERIFY(textEdit);

    // Edit and save through the private slot (same path as Ctrl+S)
    textEdit->appendPlainText(QStringLiteral("新增一行 中文 ABC")); // real edit -> modified
    QVERIFY(textEdit->document()->isModified());
    const QString updated = textEdit->toPlainText();
    QVERIFY(QMetaObject::invokeMethod(&editor, "saveFile", Qt::DirectConnection));

    QByteArray onDisk;
    QFile rf(path);
    QVERIFY(rf.open(QIODevice::ReadOnly));
    onDisk = rf.readAll();
    rf.close();

    // Must still be GB18030 on disk (no silent conversion to UTF-8)
    QCOMPARE(onDisk, encode(updated, "GB18030"));
    QVERIFY(!textEdit->document()->isModified());
}

QTEST_MAIN(TextEditorTest)
#include "texteditor_test.moc"
