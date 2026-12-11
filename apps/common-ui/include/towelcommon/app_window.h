#pragma once

#include <QMainWindow>
#include <QString>

namespace towel::ui {

class AppWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit AppWindow(const QString& appName, QWidget* parent = nullptr);

protected:
    void applyDefaultTheme();

private:
    QString m_appName;
};

} // namespace towel::ui
