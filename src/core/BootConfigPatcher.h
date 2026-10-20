#pragma once

#include <QDir>
#include <QFile>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <functional>

namespace lufus {

class BootConfigPatcher
{
public:
  struct Result
  {
    int filesScanned = 0;
    int filesPatched = 0;
    QStringList errors;
    QStringList patchedFiles;
  };

  using LogFn = std::function<void(const QString &)>;

  static Result patch(const QString &rootDir, const QString &isoLabel,
                      const QString &mediaLabel, const LogFn &log = nullptr,
                      const QString &persistenceToken = QString());
};

} // namespace lufus
