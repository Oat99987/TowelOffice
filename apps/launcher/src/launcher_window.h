#pragma once

#include "towelcommon/app_window.h"

#include <QLabel>
#include <QListWidget>

class LauncherWindow : public towel::ui::AppWindow {
    Q_OBJECT

public:
    explicit LauncherWindow(QWidget* parent = nullptr);

private:
    void buildUi();
    void launchSelected();

    QListWidget* m_apps = nullptr;
    QLabel* m_description = nullptr;
};
