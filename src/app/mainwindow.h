#pragma once

#include <QMainWindow>

namespace civ {

// Skeleton only; the views follow docs/ui-draft from package P06 on.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void showAbout();
};

} // namespace civ
