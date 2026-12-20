#include <QApplication>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QStyle>
#include <QSvgRenderer>
#include <QSystemTrayIcon>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "battery/BatteryReader.h"
#include "bluetooth/BluetoothManager.h"
#include "settings/SettingsWindow.h"
#include "taskbar/TaskbarWidget.h"

namespace {

QIcon loadFixedAppIcon(const QApplication &app)
{
    QSvgRenderer renderer(QStringLiteral(":/icons/icon.svg"));
    if (renderer.isValid()) {
        QPixmap pm(32, 32);
        pm.fill(Qt::transparent);

        QPainter painter(&pm);
        renderer.render(&painter);
        return QIcon(pm);
    }

    QIcon directIcon(QStringLiteral(":/icons/icon.svg"));
    if (!directIcon.isNull()) {
        return directIcon;
    }

    return app.style()->standardIcon(QStyle::SP_ComputerIcon);
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("BlueBat");
    app.setQuitOnLastWindowClosed(false);

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"BlueBat_SingleInstance_Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (mutex) CloseHandle(mutex);
        return 0;
    }

    BatteryReader batteryReader;
    BluetoothManager btManager(&batteryReader);
    SettingsWindow settings;
    TaskbarWidget taskbar;

    const QIcon appIcon = loadFixedAppIcon(app);
    app.setWindowIcon(appIcon);

    QSystemTrayIcon trayIcon(appIcon);
    trayIcon.setToolTip("BlueBat");

    QMenu trayMenu;
    QAction *openSettingsAction = trayMenu.addAction("");
    QAction *refreshAction = trayMenu.addAction("");
    trayMenu.addSeparator();
    QAction *quitAction = trayMenu.addAction("");

    auto applyTrayLanguage = [&]() {
        const bool en = (settings.language() == "en");
        openSettingsAction->setText(en ? "Settings" : "Ustawienia");
        refreshAction->setText(en ? "Refresh now" : "Odśwież teraz");
        quitAction->setText(en ? "Quit" : "Wyjdź");
    };
    applyTrayLanguage();

    QVector<BluetoothDeviceInfo> lastDevices;

    auto applyToTaskbar = [&]() {
        taskbar.setLanguage(settings.language());
        taskbar.setIconColor(settings.iconColor());
        taskbar.setTextColor(settings.textColor());
        taskbar.setFontSize(settings.fontSize());
        taskbar.setBatteryStyle(settings.batteryStyle());
        taskbar.setBatteryIconColor(settings.batteryIconColor());

        QVector<BluetoothDeviceInfo> combined = lastDevices;
        combined.append(settings.customDevices());

        taskbar.updateDevices(
            combined,
            settings.blockedIds(),
            settings.showOnlyConnected()
        );
    };

    QObject::connect(&btManager, &BluetoothManager::devicesUpdated, &app,
        [&](const QVector<BluetoothDeviceInfo> &devices) {
            lastDevices = devices;
            settings.updateKnownDevices(devices);
            applyToTaskbar();
        });

    QObject::connect(&settings, &SettingsWindow::settingsChanged, &app, [&]() {
        applyTrayLanguage();
        btManager.startPolling(settings.pollIntervalSeconds() * 1000);
        applyToTaskbar();
    });

    QObject::connect(&settings, &SettingsWindow::refreshRequested, &btManager, &BluetoothManager::refreshNow);
    QObject::connect(&settings, &SettingsWindow::resetOrderRequested, &app, [&]() {
        taskbar.resetOrder();
        applyToTaskbar();
    });

    QObject::connect(&taskbar, &TaskbarWidget::openSettingsRequested, &settings, [&]() {
        settings.show();
        settings.raise();
        settings.activateWindow();
    });

    QObject::connect(&taskbar, &TaskbarWidget::blockDeviceRequested, &settings,
        &SettingsWindow::blockDevice);

    QObject::connect(openSettingsAction, &QAction::triggered, &settings, [&]() {
        settings.show();
        settings.raise();
        settings.activateWindow();
    });
    QObject::connect(refreshAction, &QAction::triggered, &btManager, &BluetoothManager::refreshNow);
    QObject::connect(quitAction, &QAction::triggered, &app, &QApplication::quit);

    trayIcon.setContextMenu(&trayMenu);
    trayIcon.show();

    btManager.startPolling(settings.pollIntervalSeconds() * 1000);

    int ret = app.exec();
    if (mutex) CloseHandle(mutex);
    return ret;
}