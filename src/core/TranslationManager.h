//--- Менеджер переводов: загрузка/переключение языков ---
#pragma once

#include <QObject>
#include <QTranslator>
#include <QString>

namespace lufsus {

class TranslationManager : public QObject {
    Q_OBJECT

public:
    enum class Language {
        System,
        Russian,
        English
    };

    explicit TranslationManager(QObject *parent = nullptr);
    ~TranslationManager();

    static QString languageCode(Language lang);
    static QString languageName(Language lang);

    void setLanguage(Language lang);
    Language currentLanguage() const;

signals:
    void languageChanged(Language lang);

private:
    QTranslator m_translator;
    QTranslator m_qtTranslator;
    Language m_currentLanguage = Language::System;
    bool m_loaded = false;
};

} // namespace lufsus