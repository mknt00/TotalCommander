#include "tools.h"

#include <QCoreApplication>
#include <QDir>
#include <QtDebug>


Q_LOGGING_CATEGORY(qtermwidgetLogger, "qtermwidget", QtWarningMsg)

/*! Helper function to get possible location of layout files.
By default the KB_LAYOUT_DIR is used (linux/BSD/macports).
But in some cases (apple bundle) there can be more locations).
*/
QString get_kb_layout_dir()
{
//    qDebug() << __FILE__ << __FUNCTION__;

    QString rval = QString();
    // Candidates: compile-time install prefix, then locations relative to the
    // running binary so an in-tree build finds the sources and a portable
    // install finds data shipped next to the executable.
    QStringList candidates;
    candidates << QLatin1String(KB_LAYOUT_DIR)
               << QCoreApplication::applicationDirPath() + QLatin1String("/../src/lib/kb-layouts")
               << QCoreApplication::applicationDirPath() + QLatin1String("/kb-layouts");

    for (const QString &candidate : candidates) {
        QDir d(candidate);
        if (d.exists())
            return candidate + QLatin1Char('/');
    }

#ifdef Q_OS_MAC
    // subdir in the app location
    QDir d(QCoreApplication::applicationDirPath() + QLatin1String("/kb-layouts/"));
    //qDebug() << d.path();
    if (d.exists())
        return QCoreApplication::applicationDirPath() + QLatin1String("/kb-layouts/");

    d.setPath(QCoreApplication::applicationDirPath() + QLatin1String("/../Resources/kb-layouts/"));
    if (d.exists())
        return QCoreApplication::applicationDirPath() + QLatin1String("/../Resources/kb-layouts/");
#endif
    //qDebug() << "Cannot find KB_LAYOUT_DIR. Default:" << k;
    return QString();
}

/*! Helper function to add custom location of color schemes.
*/
namespace {
    QStringList custom_color_schemes_dirs;
}
void add_custom_color_scheme_dir(const QString& custom_dir)
{
    if (!custom_color_schemes_dirs.contains(custom_dir))
        custom_color_schemes_dirs << custom_dir;
}

/*! Helper function to get possible locations of color schemes.
By default the COLORSCHEMES_DIR is used (linux/BSD/macports).
But in some cases (apple bundle) there can be more locations).
*/
const QStringList get_color_schemes_dirs()
{
//    qDebug() << __FILE__ << __FUNCTION__;

    QStringList rval;
    // Same candidate order as get_kb_layout_dir(): install prefix first,
    // then executable-relative locations.
    QStringList candidates;
    candidates << QLatin1String(COLORSCHEMES_DIR)
               << QCoreApplication::applicationDirPath() + QLatin1String("/../src/lib/color-schemes")
               << QCoreApplication::applicationDirPath() + QLatin1String("/color-schemes");

    for (const QString &candidate : candidates) {
        QDir d(candidate);
        if (d.exists())
            rval << candidate + QLatin1Char('/');
    }

#ifdef Q_OS_MAC
    // subdir in the app location
    QDir d(QCoreApplication::applicationDirPath() + QLatin1String("/color-schemes/"));
    //qDebug() << d.path();
    if (d.exists())
    {
        rval << (QCoreApplication::applicationDirPath() + QLatin1String("/color-schemes/"));
    }
    d.setPath(QCoreApplication::applicationDirPath() + QLatin1String("/../Resources/color-schemes/"));
    if (d.exists())
    {
        rval << (QCoreApplication::applicationDirPath() + QLatin1String("/../Resources/color-schemes/"));
    }
#endif

    for (const QString& custom_dir : std::as_const(custom_color_schemes_dirs))
    {
        QDir d(custom_dir);
        if (d.exists())
            rval << custom_dir;
    }
#ifdef QT_DEBUG
    if(!rval.isEmpty()) {
        qDebug() << "Using color-schemes: " << rval;
    } else {
        qDebug() << "Cannot find color-schemes in any location!";
    }
#endif
    return rval;
}
