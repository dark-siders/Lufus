//--- Менеджер переводов: загрузка/переключение языков ---
#include "core/TranslationManager.h"

#include <QApplication>
#include <QDir>
#include <QLocale>
#include <QLibraryInfo>
#include <QStandardPaths>
#include <QDebug>

namespace lufsus {

TranslationManager::TranslationManager(QObject *parent)
    : QObject(parent)
{
    // Загружаем системный язык по умолчанию
    setLanguage(Language::System);
}

TranslationManager::~TranslationManager() = default;

QString TranslationManager::languageCode(Language lang)
{
    switch (lang) {
        case Language::Russian: return QStringLiteral("ru");
        case Language::English: return QStringLiteral("en");
        case Language::System:
        default: return QLocale::system().name().left(2);
    }
}

QString TranslationManager::languageName(Language lang)
{
    switch (lang) {
        case Language::Russian: return QStringLiteral("Русский");
        case Language::English: return QStringLiteral("English");
        case Language::System:
        default: return tr("Системный");
    }
}

void TranslationManager::setLanguage(Language lang)
{
    if (lang == m_currentLanguage) {
        return;
    }

    // Удаляем старый переводчик
    qApp->removeTranslator(&m_translator);

    const QString langCode = languageCode(lang);
    bool loaded = false;

    // Пытаемся загрузить перевод приложения
    const QString appTransPath = QString(":/translations/lufus_%1").arg(langCode);
    if (m_translator.load(appTransPath)) {
        loaded = true;
    }

    // Также загружаем системные переводы Qt
    static QTranslator qtTranslator;
    const QString qtTransPath = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (qtTranslator.load(QLocale(langCode), "qtbase", "_", qtTransPath)) {
        qApp->installTranslator(&qtTranslator);
    }

    if (loaded) {
        qApp->installTranslator(&m_translator);
    }

    m_currentLanguage = lang;
    emit languageChanged(lang);
}

TranslationManager::Language TranslationManager::currentLanguage() const
{
    return m_currentLanguage;
}

} // namespace lufsus