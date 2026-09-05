#include "localizationmanager.h"
#include <QApplication>
#include <QDir>
#include <QStandardPaths>
#include <QTranslator>
#include <QLocale>
#include <QDebug>

LocalizationManager::LocalizationManager(QObject *parent)
    : QObject(parent)
    , m_translator(nullptr)
    , m_qtTranslator(nullptr)
    , m_currentLanguage("en")
{
    loadAvailableLanguages();
    loadLanguage("en"); // Default to English
}

LocalizationManager::~LocalizationManager()
{
    if (m_translator) {
        qApp->removeTranslator(m_translator);
        delete m_translator;
    }
    if (m_qtTranslator) {
        qApp->removeTranslator(m_qtTranslator);
        delete m_qtTranslator;
    }
}

void LocalizationManager::loadAvailableLanguages()
{
    // For simplicity, we'll hardcode the supported languages
    m_availableLanguages << "en" << "zh";
}

bool LocalizationManager::loadLanguage(const QString &languageCode)
{
    if (m_availableLanguages.contains(languageCode)) {
        // Create new translators
        QTranslator *newTranslator = new QTranslator(this);
        QTranslator *newQtTranslator = new QTranslator(this);

        QString languageFile = getLanguageFile(languageCode);

        if (newTranslator->load(languageFile)) {
            // Remove old translators if they exist
            if (m_translator) {
                qApp->removeTranslator(m_translator);
                delete m_translator;
            }

            if (m_qtTranslator) {
                qApp->removeTranslator(m_qtTranslator);
                delete m_qtTranslator;
            }

            m_translator = newTranslator;
            m_qtTranslator = newQtTranslator;

            // Install new translators
            qApp->installTranslator(m_translator);
            qApp->installTranslator(m_qtTranslator);

            m_currentLanguage = languageCode;
            return true;
        } else {
            delete newTranslator;
            delete newQtTranslator;
        }
    }
    return false;
}

bool LocalizationManager::switchLanguage(const QString &languageCode)
{
    return loadLanguage(languageCode);
}

QString LocalizationManager::getCurrentLanguage() const
{
    return m_currentLanguage;
}

QStringList LocalizationManager::getAvailableLanguages() const
{
    return m_availableLanguages;
}

QString LocalizationManager::translate(const QString &context, const QString &sourceText) const
{
    return QObject::tr(sourceText.toStdString().c_str(), context.toStdString().c_str());
}

QString LocalizationManager::translate(const QString &sourceText) const
{
    return QObject::tr(sourceText.toStdString().c_str());
}

QString LocalizationManager::getLanguageFile(const QString &languageCode) const
{
    // qt6_add_translations embeds the .qm files under the /i18n resource
    // prefix (see build/.rcc/TotalCommander_translations.qrc), so the bare
    // filename used to make QTranslator::load() always fail.
    return QStringLiteral(":/i18n/totalcommander_%1").arg(languageCode);
}