//--- Окно «О программе» ---
#pragma once

#include <QDialog>

namespace lufsus {

class AboutDialog : public QDialog {
  Q_OBJECT

public:
  explicit AboutDialog(QWidget *parent = nullptr);
};

} // namespace lufsus