#ifndef FONTMANAGER_H
#define FONTMANAGER_H

#include <QFont>
#include <QString>
#include <QStringList>

namespace FontManager {

QStringList commonMonospaceFamilies();

QString monospaceFamily();
int monospaceFontSize();

QFont monospaceFont(int pointSize = -1);

} // namespace FontManager

#endif // FONTMANAGER_H
