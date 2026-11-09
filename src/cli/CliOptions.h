//--- Параметры командной строки для записи без GUI ---
#pragma once

#include "core/Types.h"

#include <QCommandLineOption>
#include <QList>
#include <QString>

class QCommandLineParser;

namespace lufus {

/// Разобранные опции CLI-режима.
///
/// Структура отделена от запуска: разбор и проверки значений тестируются без
/// устройств, привилегий и Qt Widgets. Всё, что относится к подготовке задания
/// (образ, устройство, вывод), делает CliRunner.
struct CliOptions
{
  bool active = false;            ///< Найдена хотя бы одна опция CLI-записи

  QString imagePath;              ///< --image / --iso
  QString devicePath;             ///< --device
  WriteMode mode = WriteMode::Iso;

  FileSystemKind fileSystem = FileSystemKind::Fat32;
  PartitionScheme scheme = PartitionScheme::Mbr;
  TargetSystem target = TargetSystem::Bios;
  quint32 clusterSize = 0;        ///< 0 — размер по умолчанию для ФС
  QString volumeLabel;

  bool fullFormat = false;
  quint64 persistenceBytes = 0;
  bool eraseRandom = false;
  bool extendedLabel = false;
  bool verify = true;

  int wimIndex = 0;
  QString wtgUser;
  QString wtgPassword;
  bool wtgNoBypass = false;
  bool wtgDisableTelemetry = false;
  bool wtgOptionsSet = false;

  bool winBypass = false;
  QString winUser;
  QString winPassword;
  bool winTelemetry = false;
  bool winSkuSiPolicy = false;
  bool windowsOptionsSet = false;

  bool allowInternal = false;
  bool assumeYes = false;
  bool dryRun = false;
  bool json = false;
  bool quiet = false;
  bool listEditions = false;

  QString error;                  ///< Непусто — опции некорректны

  /// Опции для QCommandLineParser. Описания английские (исходный язык проекта),
  /// русские версии лежат в lufus_ru.ts.
  static QList<QCommandLineOption> makeOptions();

  /// Был ли вызван CLI-режим записи. Проверка по argv нужна ДО создания
  /// QApplication: без дисплея графическое приложение падает ещё до разбора.
  static bool isInvocation(const QStringList &args);
  static bool isInvocation(int argc, char *argv[]);

  /// Прочитать значения из уже разобранного парсера и проверить их сочетания.
  static CliOptions fromParser(const QCommandLineParser &parser);
};

} // namespace lufus
