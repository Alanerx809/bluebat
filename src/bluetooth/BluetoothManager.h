#pragma once

#include "bluetooth/DeviceTypes.h"

#include <QObject>
#include <QTimer>

class BatteryReader;

class BluetoothManager : public QObject
{
    Q_OBJECT

public:
    explicit BluetoothManager(BatteryReader *batteryReader, QObject *parent = nullptr);

    void startPolling(int intervalMs = 15000);
    void stopPolling();
    void refreshNow();

signals:
    void devicesUpdated(const QVector<BluetoothDeviceInfo> &devices);

private:
    QVector<BluetoothDeviceInfo> querySystemDevices() const;
    static DeviceKind guessKind(const QString &name);

    BatteryReader *m_batteryReader = nullptr;
    QTimer *m_timer = nullptr;
};