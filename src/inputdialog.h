#pragma once

#include <QString>
#include <QStringList>
#include <QLineEdit>

class QWidget;

/**
 * @brief Themed replacement for the small QInputDialog popups.
 *
 * Provides styled single-line text, integer, list and password prompts with a
 * consistent layout and OK/Cancel button box. Mirrors the QInputDialog API so
 * existing call sites can be swapped with minimal changes.
 */
class InputDialog
{
public:
    static QString getText(const QString &title, const QString &label,
                           const QString &text, bool *ok,
                           QWidget *parent = nullptr,
                           QLineEdit::EchoMode echo = QLineEdit::Normal);

    static int getInt(const QString &title, const QString &label,
                      int value, int min, int max, int step,
                      bool *ok, QWidget *parent = nullptr);

    static QString getItem(const QString &title, const QString &label,
                           const QStringList &items, int current, bool editable,
                           bool *ok, QWidget *parent = nullptr);
};
