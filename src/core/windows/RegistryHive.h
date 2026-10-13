#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace lufsus {

/// Одно значение типа REG_DWORD для офлайн-правки реестра
struct RegistryDword
{
  QString name;
  quint32 value = 1;
};

/// Офлайн-редактор реестра в hive, извлечённом из boot.wim.
///
/// Правка идёт через reged из пакета chntpw: генерируем .reg, импортируем его
/// в hive и проверяем результат обратным экспортом. Свой разбор формата hive
/// не нужен и был бы большой дополнительной поверхностью ошибок.
///
/// Ни одна операция не вызывает shell: только QProcess со списком аргументов.
class RegistryHive
{
public:
  /// Возвращает true, если отмена запрошена
  using CancelFn = std::function<bool()>;

  /// Виртуальный корень, под которым reged показывает hive. Аналог того, как
  /// Rufus монтирует офлайн-hive через MountRegistryHive в HKLM.
  static QString defaultPrefix();

  /// Путь к ключу параметров установки внутри SYSTEM hive.
  /// Офлайн это «\Setup\LabConfig», в загруженной системе — HKLM\SYSTEM\Setup\LabConfig.
  static QString labConfigPath();

  /// Путь к SYSTEM hive внутри boot.wim. Именно этот файл правится офлайн;
  /// install.wim Rufus открывает только на чтение, и мы так же.
  static QString systemHivePathInWim();

  /// Пять ключей обхода проверок: Rufus (src/wue.c) пишет три (TPM, Secure Boot,
  /// RAM), плюс BypassCPUCheck и BypassStorageCheck — их проверяют Windows 11
  /// 24H2+ (см. hardwareBypassNames в .cpp).
  static QStringList hardwareBypassNames();

  /// Утилита не найдена в PATH
  static bool isAvailable();

  /// Полный путь к reged либо пустая строка
  static QString executablePath();

  /// Внятное объяснение вместо ошибки, если утилиты нет
  static QString missingReason();

  /// Содержимое .reg для импорта. Утилита не требуется.
  ///
  /// Кодировка ANSI, переводы строк CRLF — так пишет Rufus, и так reged
  /// читает без BOM. Имена ключей и значений мы задаём сами, поэтому
  /// экранирование нужно только ради проверки входных данных.
  static QByteArray buildImportReg(const QString &prefix, const QString &keyPath,
                                   const QList<RegistryDword> &values);

  /// Разбор .reg, полученного обратным экспортом reged.
  /// Возвращает значения DWORD поименованных параметров; отсутствующие
  /// не попадают в результат, поэтому размер ответа меньше names.size(),
  /// если чего-то не хватает. Утилита не требуется.
  static QList<quint32> parseDwords(const QByteArray &reg, const QString &prefix,
                                    const QString &keyPath, const QStringList &names);

  /// Правка hive-файла: `reged -C -I <hive> <prefix> <file.reg>`.
  /// -C обязателен — без него reged лишь предлагает сохранить hive и молча
  /// ничего не записывает. Ключ создаётся, если его нет.
  static bool writeDwords(const QString &hivePath, const QString &prefix, const QString &keyPath,
                          const QList<RegistryDword> &values, const CancelFn &isCancelled = {},
                          QString *error = nullptr);

  /// Проверка обратным экспортом: `reged -x <hive> <prefix> <key> <file.reg>`.
  /// Убеждаемся, что все имена на месте и равны ожидаемому значению.
  /// reged при отсутствующем ключе печатает в stdout «not found» и всё равно
  /// создаёт файл с одной шапкой, поэтому успех по коду возврата не годен —
  /// смотрим только на содержимое.
  static bool verifyDwords(const QString &hivePath, const QString &prefix, const QString &keyPath,
                           const QStringList &names, quint32 expected,
                           const CancelFn &isCancelled = {}, QString *error = nullptr);

  /// Правка вместе с проверкой: сначала импорт, затем обратный экспорт.
  static bool applyDwords(const QString &hivePath, const QString &prefix, const QString &keyPath,
                          const QList<RegistryDword> &values, const CancelFn &isCancelled = {},
                          QString *error = nullptr);

  /// Проверка того, что префикс и путь ключа пригодны для .reg.
  /// Запрещены перевод строки и управляющие символы (ломают построчный
  /// формат .reg), а также скобки и кавычки (ломают заголовок секции).
  static bool isSafeKeySpec(const QString &prefix, const QString &keyPath, QString *error = nullptr);
};

}  // namespace lufsus