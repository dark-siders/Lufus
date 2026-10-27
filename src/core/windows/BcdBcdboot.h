#pragma once

#include <QString>
#include <QStringList>
#include <functional>

namespace lufus {

/// Генерация BCD через bcdboot.exe (как в Rufus) — более совместима с
/// придирчивыми прошивками HP/Huawei, чем ручная сборка через hivexsh.
class BcdBcdboot
{
public:
  using LogFn = std::function<void(const QString &)>;
  using CancelFn = std::function<bool()>;

  struct Options
  {
    QString wimPath;
    int imageIndex = 0;
    QString windowsMount;  ///< Примонтированный раздел с Windows (например /mnt/wtg)
    QString espMount;      ///< Примонтированный ESP (например /mnt/esp)
    QString locale = QStringLiteral("ru-RU");
    QString productName;
  };

  /// Извлечь bcdboot.exe из WIM-образа
  static bool extractBcdboot(const QString &wimPath, int imageIndex,
                            const QString &destDir, QString *destExe = nullptr,
                            QString *error = nullptr);

  /// Сгенерировать BCD через bcdboot.exe
  static bool build(const Options &options, LogFn log, CancelFn cancelled,
                    QString *error = nullptr);

  /// Доступен ли wine в системе
  static bool isWineAvailable();

  /// Путь к wine
  static QString winePath();
};

} // namespace lufus
