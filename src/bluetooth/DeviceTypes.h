#pragma once

#include <QString>
#include <QVector>

enum class DeviceKind {
    Headphones,
    Mouse,
    Keyboard,
    Gamepad,
    Other
};

struct BluetoothDeviceInfo {
    QString id;              // np. AA:BB:CC:DD:EE:FF lub MANUAL:...
    QString name;
    DeviceKind kind = DeviceKind::Other;
    bool connected = false;
    int batteryPercent = -1; // -1 = brak odczytu / niedostępne
    bool isCustom = false;   // true = ręcznie dodany wpis powiązany z PC
};