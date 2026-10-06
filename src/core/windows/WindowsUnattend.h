#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include "core/windows/UnattendOptions.h"

namespace lufsus {

/// Генератор autounattend.xml для офлайн-модификации Windows
///
/// Экранирование целиком на QXmlStreamWriter: ручное заменять сущности
/// нельзя — writer экранирует сам, и двойная замена ломает значения.
class WindowsUnattend
{
public:
    /// Генерирует autounattend.xml в кодировке UTF-8
    /// Возвращает пустой QByteArray при ошибке (error заполняется)
    static QByteArray generate(const UnattendOptions& opts, QString* error = nullptr);

    /// Валидация опций перед генерацией
    static bool validate(const UnattendOptions& opts, QString* error = nullptr);

    /// Проверяет, содержит ли XML секцию <WindowsPE>
    static bool hasWindowsPESection(const QByteArray& xml);

private:
    static QString buildUnattendXml(const UnattendOptions& opts);
};

} // namespace lufsus