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
        default: return tr("System language");
    }
}

void TranslationManager::setLanguage(Language lang)
{
    // Первый вызов должен всегда что-то загрузить: без этой проверки
    // значение System пропускалось и переводчик не устанавливался вовсе.
    if (m_loaded && lang == m_currentLanguage) {
        return;
    }
    m_loaded = true;
    m_currentLanguage = lang;

    // Убираем прежние переводчики, иначе они накапливаются и мешают друг другу.
    if (qApp) {
        qApp->removeTranslator(&m_translator);
        qApp->removeTranslator(&m_qtTranslator);
    }

    if (!qApp) {
        return;
    }

    // Системный язык конкретизируем до кода локали, иначе в путь попадёт
    // что-то вроде "ru_RU" или "en_US".
    const QString langCode = languageCode(lang);

    // Перевод приложения лежит в ресурсах.
    const QString appTransPath = QString(":/translations/lufus_%1.qm").arg(langCode);
    if (m_translator.load(appTransPath)) {
        qApp->installTranslator(&m_translator);
    }

    // Переводы самой Qt берём из её каталога (диалоги, стандартные строки).
    const QString qtTransPath = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (m_qtTranslator.load(QLocale(langCode), QStringLiteral("qtbase"),
                            QStringLiteral("_"), qtTransPath)) {
        qApp->installTranslator(&m_qtTranslator);
    }

    emit languageChanged(lang);
}

TranslationManager::Language TranslationManager::currentLanguage() const
{
    return m_currentLanguage;
}

} // namespace lufsus