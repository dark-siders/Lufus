//--- Расширенная метка тома: autorun.inf и иконка в корне носителя (как Rufus) ---
#pragma once

#include <QByteArray>
#include <QString>

namespace lufus {

class AutorunFiles {
public:
  /// Имя файла иконки на носителе (на него ссылается autorun.inf)
  static QString iconFileName();

  /// Содержимое autorun.inf для метки тома: UTF-8, переводы строк CRLF.
  /// Строка label пропускается, если метка пустая.
  static QByteArray infContents(const QString &volumeLabel);

  /// Записать autorun.inf и иконку (из ресурса `:/autorun/autorun.ico`)
  /// в корень смонтированного раздела. Косметика: вызывающая сторона при
  /// ошибке показывает предупреждение.
  static bool write(const QString &mountPoint, const QString &volumeLabel, QString *error);

  /// То же, но с явными байтами иконки (для тестов, без Qt-ресурсов)
  static bool writeFiles(const QString &mountPoint, const QString &volumeLabel,
                         const QByteArray &iconData, QString *error);
};

} // namespace lufus
