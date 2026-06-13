#ifndef LOCALIZATIONMANAGER_H
#define LOCALIZATIONMANAGER_H

#include <QObject>
#include <QTranslator>
#include <QLocale>
#include <QStringList>

class LocalizationManager : public QObject
{
    Q_OBJECT

public:
    explicit LocalizationManager(QObject *parent = nullptr);
    ~LocalizationManager();

    bool loadLanguage(const QString &languageCode);
    bool switchLanguage(const QString &languageCode);
    QString getCurrentLanguage() const;
    QStringList getAvailableLanguages() const;
    QString translate(const QString &context, const QString &sourceText) const;
    QString translate(const QString &sourceText) const;

private:
    void loadAvailableLanguages();
    QString getLanguageFile(const QString &languageCode) const;

    QTranslator *m_translator;
    QTranslator *m_qtTranslator;
    QString m_currentLanguage;
    QStringList m_availableLanguages;
};

#endif // LOCALIZATIONMANAGER_H