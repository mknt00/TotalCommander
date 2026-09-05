#include "fontmanager.h"
#include <QFontDatabase>
#include <QSettings>
#include <QSet>

namespace {

QStringList knownMonospaceFamilies()
{
    return {
        // Latin
        QStringLiteral("JetBrains Mono"),
        QStringLiteral("Cascadia Code"),
        QStringLiteral("Cascadia Mono"),
        QStringLiteral("Consolas"),
        QStringLiteral("Source Code Pro"),
        QStringLiteral("Fira Code"),
        QStringLiteral("Ubuntu Mono"),
        QStringLiteral("DejaVu Sans Mono"),
        QStringLiteral("Liberation Mono"),
        QStringLiteral("Courier New"),
        // CJK
        QStringLiteral("Sarasa Mono SC"),
        QStringLiteral("Noto Sans Mono CJK SC"),
        QStringLiteral("Noto Sans Mono CJK TC"),
        QStringLiteral("Noto Sans Mono CJK JP"),
        QStringLiteral("WenQuanYi Zen Hei Mono"),
        QStringLiteral("WenQuanYi Micro Hei Mono")
    };
}

} // namespace

namespace FontManager {

QStringList commonMonospaceFamilies()
{
    const QStringList installedFamilies = QFontDatabase::families();
    const QSet<QString> installed(installedFamilies.cbegin(), installedFamilies.cend());
    QStringList result;
    for (const QString &family : knownMonospaceFamilies()) {
        if (installed.contains(family))
            result << family;
    }
    return result;
}

QString monospaceFamily()
{
    QSettings settings(QStringLiteral("TotalCommander"), QStringLiteral("TotalCommander"));
    return settings.value(QStringLiteral("fonts/monospaceFamily"), QString()).toString();
}

int monospaceFontSize()
{
    QSettings settings(QStringLiteral("TotalCommander"), QStringLiteral("TotalCommander"));
    return settings.value(QStringLiteral("fonts/monospaceSize"), 10).toInt();
}

QFont monospaceFont(int pointSize)
{
    const QString family = monospaceFamily();

    QFont font;
    if (!family.isEmpty() && QFontDatabase::families().contains(family)) {
        font.setFamily(family);
    } else {
        font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    }
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);

    if (pointSize < 0)
        pointSize = monospaceFontSize();
    if (pointSize > 0)
        font.setPointSize(pointSize);

    return font;
}

} // namespace FontManager
