#pragma once

#include "towelcommon/app_window.h"

#include <QString>

class LauncherWindow : public towel::ui::AppWindow {
    Q_OBJECT

public:
    explicit LauncherWindow(QWidget* parent = nullptr);

private:
    void buildUi();
    void launchApp(const QString& exe, const QString& name);
    void openRecent(const QString& path);
};
