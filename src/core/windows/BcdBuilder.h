//--- Сборка BCD для Windows To Go: device-element, подстановка шаблона, hivexsh ---
#pragma once

#include <QByteArray>
#include <QString>

#include <functional>

namespace lufus {

/// Сборка собственного BCD из вендоренного шаблона BCD-SYS.
///
/// Схема: берём бинарный шаблон `BCD-NEW` (в нём нет объектов BCD), копируем его
/// во временный файл, подставляем значения в скрипт `winload.hivex` и выполняем
/// `hivexsh -w <hive> -f <script>`. Скрипт создаёт объекты WBM, загрузчика
/// Windows и resume-приложения; объекты добавляются один раз, поэтому сборка
/// всегда идёт на свежей копии шаблона.
///
/// Никакого shell: только QProcess со списком аргументов.
class BcdBuilder {
public:
  struct Options {
    QString loaderGuid;              ///< GUID загрузчика Windows (без скобок)
    QString resumeGuid;              ///< GUID объекта resume (без скобок)
    QByteArray diskGuid;             ///< GUID диска в порядке GPT (mixed-endian, 16 байт)
    QByteArray espPartitionGuid;     ///< GUID раздела ESP в порядке GPT
    QByteArray windowsPartitionGuid; ///< GUID раздела Windows в порядке GPT
    QString productName;             ///< DISPLAYNAME редакции; только 7-битный ASCII
    QString locale = QStringLiteral("en-US");
  };

  using LogFn = std::function<void(const QString &line)>;
  using CancelFn = std::function<bool()>;

  /// Утилита hivexsh найдена в PATH
  static bool isAvailable();

  /// Полный путь к hivexsh либо пустая строка
  static QString executablePath();

  /// Внятное объяснение вместо ошибки, если утилиты нет
  static QString missingReason();

  /// 92-байтовый device-element BCD для GPT-раздела.
  ///
  /// Раскладка: 16 нулей; 06 00…; 48 00…; GUID раздела (mixed-endian);
  /// 4 нуля; 00 (GPT) + 3 нуля; GUID диска (mixed-endian); 20 нулей.
  static QByteArray deviceElement(const QByteArray &partitionGuid,
                                  const QByteArray &diskGuid,
                                  QString *error = nullptr);

  /// Двоичное значение в формате hivexsh: `hex:<type>:01,02,ff`
  static QString hexValue(const QByteArray &bytes, int type = 3);

  /// Байты значения 24000001 (REG_MULTI_SZ): `{GUID}` в UTF-16LE + конец
  /// строки + конец списка. Всегда 80 байт для GUID в фигурных скобках.
  static QByteArray displayOrder(const QString &loaderGuid, QString *error = nullptr);

  /// Канонический GUID без скобок в нижнем регистре; пусто — мусор
  static QString normalizeGuid(const QString &guid);

  /// Проверка строки, которая попадёт в `string:` (только 7-битный ASCII,
  /// без управляющих символов и плейсхолдеров). Нужна до изменения носителя:
  /// локализованные DISPLAYNAME (например, русские) BCD записать не может.
  static bool isValidProductName(const QString &name, QString *error = nullptr);

  /// Подстановка плейсхолдеров в шаблон скрипта (содержимое читается из файла;
  /// поддерживаются пути в ресурсах `:/…`).
  static bool buildScript(const QString &scriptTemplatePath, const Options &options,
                          QString *script, QString *error = nullptr);

  /// Полный цикл: копия шаблона hive, сборка скрипта, `hivexsh -w <hive> -f <script>`.
  ///
  /// outputHivePath должен лежать в каталоге, доступном для записи (временный
  /// каталог создаёт вызывающий). Скрипт рядом с hive удаляется после запуска.
  static bool build(const QString &templateHivePath, const QString &scriptTemplatePath,
                    const QString &outputHivePath, const Options &options,
                    const LogFn &log = {}, const CancelFn &cancelled = {},
                    QString *error = nullptr);
};

}  // namespace lufus
