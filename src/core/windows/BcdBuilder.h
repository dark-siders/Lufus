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
    /// GUID загрузчика Windows (без скобок). Для `BCD-RUFUS` обязан совпадать
    /// с `kTemplateLoaderGuid`: скрипт подставляет его только в ссылки.
    QString loaderGuid;
    /// GUID объекта resume (без скобок). Для `BCD-RUFUS` — `kTemplateResumeGuid`.
    QString resumeGuid;
    QByteArray diskGuid;             ///< GUID диска в порядке GPT (mixed-endian, 16 байт)
    QByteArray espPartitionGuid;     ///< GUID раздела ESP в порядке GPT
    QByteArray windowsPartitionGuid; ///< GUID раздела Windows в порядке GPT
    QString productName;             ///< DISPLAYNAME редакции; только 7-битный ASCII
    QString locale = QStringLiteral("en-US");
  };

  using LogFn = std::function<void(const QString &line)>;
  using CancelFn = std::function<bool()>;

  /// GUID объектов загрузчика Windows и resume в шаблоне `BCD-RUFUS`.
  ///
  /// Скрипт `winload-patch-rufus.hivex` подставляет `%LOADER_GUID%` и
  /// `%RESUME_GUID%` **только в ссылки** (WBM `23000003`/`23000006`/`24000001`
  /// и загрузчик `23000003`), а сами объекты берутся из шаблона. Любое другое
  /// значение даёт висячие ссылки: `bootmgr.efi` не находит объект и падает до
  /// `winload.efi` — пустой синий экран без кода и без «:(». Значения сверены
  /// с `src/resources/windows/bcd/BCD-RUFUS`.
  static constexpr const char *kTemplateLoaderGuid = "f6839bc7-d455-11f1-a52b-e884a56b72d0";
  static constexpr const char *kTemplateResumeGuid = "f6839bc6-d455-11f1-a52b-e884a56b72d0";
  /// GUID Windows Boot Manager: его элементы 23000003/23000006 ссылаются на
  /// загрузчик и resume, а 24000001 задаёт порядок загрузки.
  static constexpr const char *kTemplateBootManagerGuid = "9dea862c-5cdd-4e70-acc1-f32b344d4795";

  /// Есть ли объект `\Objects\{guid}` в готовом hive. Нужна для проверки
  /// висячих ссылок: ссылка на несуществующий объект валит загрузку.
  static bool hiveContainsObject(const QString &hivePath, const QString &guid,
                                 QString *error = nullptr);

  /// Прочитать значение `Element` из `\Objects\{objectGuid}\Elements\<element>`.
  ///
  /// `data` — содержимое: для REG_SZ (type = 1) строка в UTF-8, для остальных
  /// типов сырые байты; `type` — тип реестра. Возвращает false, если ключа или
  /// значения нет. Нужна для проверки содержимого ссылок, а не только факта
  /// существования объектов: `hiveContainsObject` пропускает BCD, где
  /// 23000003/23000006 указывают на чужие GUID.
  static bool hiveElementValue(const QString &hivePath, const QString &objectGuid,
                               const QString &element, QByteArray *data,
                               int *type = nullptr, QString *error = nullptr);

  /// Проверить ссылки готового BCD после патча:
  ///   * WBM 23000003 → объект загрузчика;
  ///   * WBM 23000006 → объект resume;
  ///   * загрузчик 23000003 → объект resume;
  ///   * WBM 24000001 (REG_MULTI_SZ) → порядок загрузки с GUID загрузчика.
  /// Проверяются именно значения элементов: BCD с корректными объектами, но
  /// висячими ссылками загрузиться не может (bootmgr падает до winload).
  static bool verifyBootReferences(const QString &hivePath, const Options &options,
                                   QString *error = nullptr);

  /// Утилита hivexsh найдена в PATH
  static bool isAvailable();

  /// Полный путь к hivexsh либо пустая строка
  static QString executablePath();

  /// Внятное объяснение вместо ошибки, если утилиты нет
  static QString missingReason();

  /// Длина эталонного device-элемента BCD (bcdboot/Rufus) в байтах.
  ///
  /// Windows принимает только 88 байт. Элемент другой длины `bootmgr.efi`
  /// отвергает и падает **до** загрузки `winload.efi`: пустой синий экран без
  /// кода и без «:(». В BCD-SYS (`Linux/update_device.sh`) тот же элемент на 4
  /// нулевых байта длиннее, поэтому длину проверяем явно, а не по равенству с
  /// `deviceElement()`.
  static constexpr int kDeviceElementSize = 88;

  /// 88-байтовый device-element BCD для GPT-раздела.
  ///
  /// Раскладка эталона `BCD-RUFUS` (bcdboot): 16 нулей; 06 00 00 00;
  /// 00 00 00 00; 48 00 …; GUID раздела (mixed-endian); 8 нулей;
  /// GUID диска (mixed-endian); 16 нулей.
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
