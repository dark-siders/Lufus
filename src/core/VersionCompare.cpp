#include "core/VersionCompare.h"

#include <QList>
#include <QRegularExpression>
#include <QStringList>

namespace lufus {

namespace {

/// Разбирает «1.2.3-rc1+build» в список чисел [1, 2, 3].
/// Суффиксы (после «-» или «+») отбрасываются: автообновление сравнивает
/// только стабильные выпуски, теги которых всегда вида vX.Y.Z.
QList<int> parseSegments(const QString& version)
{
  QString value = normalizeVersion(version);

  const int cut = value.indexOf(QRegularExpression(QStringLiteral("[-+]")));
  if (cut >= 0) {
    value = value.left(cut);
  }

  QList<int> segments;
  const QStringList parts = value.split(QLatin1Char('.'), Qt::SkipEmptyParts);
  for (const QString& part : parts) {
    bool ok = false;
    const int number = part.toInt(&ok);
    segments.append(ok ? number : 0);
  }
  return segments;
}

} // namespace

QString normalizeVersion(const QString& version)
{
  QString value = version.trimmed();
  if (value.startsWith(QLatin1Char('v')) || value.startsWith(QLatin1Char('V'))) {
    value = value.mid(1);
  }
  return value.trimmed();
}

int compareVersions(const QString& a, const QString& b)
{
  const QList<int> left = parseSegments(a);
  const QList<int> right = parseSegments(b);

  const int count = qMax(left.size(), right.size());
  for (int i = 0; i < count; ++i) {
    const int l = i < left.size() ? left.at(i) : 0;
    const int r = i < right.size() ? right.at(i) : 0;
    if (l != r) {
      return l < r ? -1 : 1;
    }
  }
  return 0;
}

} // namespace lufus
