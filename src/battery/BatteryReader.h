#pragma once

#include <QHash>
#include <QString>

enum class BatterySource {
    None,
    PnpBluetooth,
    HidDevice,
    Cached,
    Manual
};

struct BatteryReading {
    int percent = -1; // -1 = brak odczytu
    BatterySource source = BatterySource::None;
    QString rawInfo;
};

class BatteryReader
{
public:
    BatteryReading readBattery(const QString &bluetoothId, const QString &deviceName);
    int readBatteryPercent(const QString &bluetoothId, const QString &deviceName);

private:
    int readFromPnpBluetooth(const QString &cleanMac, QString &diagOut) const;
    int readFromHid(const QString &cleanMac, const QString &lowerName, QString &diagOut) const;
    void writeDiagLog(const QString &line) const;

    mutable QHash<QString, BatteryReading> m_cache;
};