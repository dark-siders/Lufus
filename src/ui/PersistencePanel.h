//--- Панель persistence: файл casper-rw для casper-образов (Ubuntu/Debian/Mint) ---
#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QSpinBox;

namespace lufsus {

class PersistencePanel : public QWidget
{
  Q_OBJECT

public:
  explicit PersistencePanel(QWidget *parent = nullptr);

  /// Включает панель, когда образ выбран
  void setActive(bool active);
  /// Разрешает или запрещает persistence с пояснением причины
  void setSupport(bool supported, const QString &reason);
  /// Верхняя граница размера по свободному месту на носителе
  void setMaxBytes(quint64 bytes);
  /// Восстановление сохранённых значений (размер в байтах)
  void setValues(bool enabled, quint64 bytes);

  bool enabled() const;
  quint64 bytes() const;

  /// Обновить надписи после смены языка интерфейса
  void retranslate();

Q_SIGNALS:
  void optionsChanged();

private:
  void updateEnabledState();

  QCheckBox *m_check = nullptr;
  QLabel *m_sizeCaption = nullptr;
  QSpinBox *m_size = nullptr;

  bool m_active = false;
  bool m_supported = false;
  QString m_reason;
};

} // namespace lufsus
