//--- Обнаружение установочного образа Windows: sources/install.*, boot.wim, ei.cfg ---
#pragma once

#include <QString>
#include <QStringList>

namespace lufsus {

/// Редакция Windows внутри install.wim. Заполняется на шаге 9.3 через wimlib-imagex
struct WindowsEdition {
  int index = 0;             ///< Индекс образа в WIM, начиная с 1
  QString name;              ///< «Windows 11 Pro»
  QString displayName;       ///< «Windows 11 Pro» из DISPLAYNAME
  QString description;       ///< «Издание Windows 11 Pro»
  QString architecture;      ///< x86_64 / x86 / arm64
  QString build;
  QString language;          ///< BCP-47 или код языка образа
  quint64 size = 0;          ///< Развёрнутый размер в байтах
};

struct WindowsImageInfo {
  bool valid = false;              ///< Образ разобран (не обязательно Windows)
  bool isWindows = false;
  bool isWindows11 = false;
  /// На этой сборке OOBE требует учётную запись Microsoft — нужен обход (Win11 22H2+)
  bool needsOnlineAccountBypass = false;

  bool hasInstallWim = false;
  bool hasInstallEsd = false;
  bool hasBootWim = false;
  bool hasRecoveryWim = false;
  bool hasAppraiserRes = false;
  bool hasSkuSiPolicy = false;

  QString installImagePath;   ///< Путь внутри образа: sources/install.wim или .esd
  QString bootImagePath;      ///< sources/boot.wim
  QString recoveryImagePath;  ///< sources/winre.wim

  QString channel;            ///< Retail, OEM, VL из ei.cfg
  QString editionId;          ///< Professional, Home и т.п.
  QString languageCode;       ///< 0409 и т.п.
  QString eiCfg;              ///< Сырое содержимое ei.cfg — попадает в журнал
  int build = 0;              ///< Номер сборки: 22000, 22631, 19045…

  quint64 installImageSize = 0;  ///< Размер install.wim/esd в байтах
  quint64 contentSize = 0;       ///< Суммарный объём обычных файлов в образе
  bool installImageExceeds4GiB = false;

  QStringList notes;          ///< Некритичные замечания для журнала и подсказок
};

class WindowsImage {
public:
  /// Разбор ISO: ищем sources/install.*, boot.wim, winre.wim и читаем ei.cfg
  static WindowsImageInfo inspectIso(const QString &imagePath, QString *error = nullptr);

  /// Разбор уже распакованного каталога носителя — тот же набор файлов, но с диска
  static WindowsImageInfo inspectDirectory(const QString &rootDir);

  /// Нужна ли модификация OOBE: Windows 11 22H2 и новее (сборка 22621+)
  static bool needsOnlineAccountBypass(int build);

  /// «Windows 11 (build 22631) Professional» — короткое имя для журнала и UI
  static QString describe(const WindowsImageInfo &info);

  /// Поместится ли содержимое образа на носитель такого объёма
  static bool fitsDevice(const WindowsImageInfo &info, quint64 deviceBytes);
};

} // namespace lufsus