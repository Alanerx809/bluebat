#include "bluetooth/BluetoothManager.h"
#include "battery/BatteryReader.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <bluetoothapis.h>
#include <setupapi.h>
#include <initguid.h>
#include <devpkey.h>

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QString>

// {104EA319-6EE2-4701-BD47-8DDBF425BBE5}, PID 2
DEFINE_DEVPROPKEY(DEVPKEY_Bluetooth_Battery_Mgr,
    0x104EA319, 0x6EE2, 0x4701, 0xBD, 0x47, 0x8D, 0xDB, 0xF4, 0x25, 0xBB, 0xE5, 2);

namespace {

QString normalizeHex(const QString &s)
{
    QString out = s.toUpper();
    out.remove(':');
    out.remove('-');
    out.remove(' ');
    return out;
}

QString getStringProp(HDEVINFO devInfo, SP_DEVINFO_DATA &devData, const DEVPROPKEY &key)
{
    DEVPROPTYPE propType = 0;
    DWORD requiredSize = 0;
    SetupDiGetDevicePropertyW(devInfo, &devData, &key, &propType, nullptr, 0, &requiredSize, 0);
    if (requiredSize < sizeof(wchar_t)) {
        return {};
    }

    QByteArray buf(static_cast<int>(requiredSize), 0);
    if (!SetupDiGetDevicePropertyW(
            devInfo,
            &devData,
            &key,
            &propType,
            reinterpret_cast<PBYTE>(buf.data()),
            requiredSize,
            &requiredSize,
            0)) {
        return {};
    }

    return QString::fromWCharArray(reinterpret_cast<const wchar_t *>(buf.constData())).trimmed();
}

QString extractMacFromInstanceId(const QString &instanceId)
{
    static const QRegularExpression re(QStringLiteral("([0-9A-Fa-f]{12})"));
    const QRegularExpressionMatch m = re.match(instanceId);
    if (!m.hasMatch()) {
        return {};
    }

    const QString raw = m.captured(1).toUpper();
    return QString("%1:%2:%3:%4:%5:%6")
        .arg(raw.mid(0, 2), raw.mid(2, 2), raw.mid(4, 2),
             raw.mid(6, 2), raw.mid(8, 2), raw.mid(10, 2));
}

bool isGenericBleServiceName(const QString &name)
{
    const QString n = name.toLower();
    return n.contains("rodzajow")
        || n.contains("usługa")
        || n.contains("usluga")
        || n.contains("generic")
        || n.contains("service")
        || n.contains("bluetooth le device")
        || n.contains("urządzenie bluetooth le")
        || n.contains("urzadzenie bluetooth le")
        || n.contains("gatt")
        || n.contains("battery")
        || n.contains("bateri");
}

} // namespace

BluetoothManager::BluetoothManager(BatteryReader *batteryReader, QObject *parent)
    : QObject(parent),
      m_batteryReader(batteryReader),
      m_timer(new QTimer(this))
{
    connect(m_timer, &QTimer::timeout, this, &BluetoothManager::refreshNow);
}

void BluetoothManager::startPolling(int intervalMs)
{
    m_timer->start(intervalMs);
    refreshNow();
}

void BluetoothManager::stopPolling()
{
    m_timer->stop();
}

void BluetoothManager::refreshNow()
{
    emit devicesUpdated(querySystemDevices());
}

DeviceKind BluetoothManager::guessKind(const QString &name)
{
    const QString n = name.toLower();
    if (n.contains("head") || n.contains("buds") || n.contains("airpods")
        || n.contains("wh-") || n.contains("wf-") || n.contains("jbl")
        || n.contains("audio") || n.contains("speaker") || n.contains("słuchaw")) {
        return DeviceKind::Headphones;
    }
    if (n.contains("mouse") || n.contains("mysz")) {
        return DeviceKind::Mouse;
    }
    if (n.contains("keyb") || n.contains("klaw") || n.contains("kb")) {
        return DeviceKind::Keyboard;
    }
    if (n.contains("xbox") || n.contains("controller") || n.contains("gamepad") || n.contains("pad")) {
        return DeviceKind::Gamepad;
    }
    return DeviceKind::Other;
}

QVector<BluetoothDeviceInfo> BluetoothManager::querySystemDevices() const
{
    QVector<BluetoothDeviceInfo> devices;
    QSet<QString> seenMacs;

    // 1. Classic Bluetooth
    BLUETOOTH_DEVICE_SEARCH_PARAMS searchParams = {};
    searchParams.dwSize = sizeof(BLUETOOTH_DEVICE_SEARCH_PARAMS);
    searchParams.fReturnAuthenticated = TRUE;
    searchParams.fReturnRemembered = TRUE;
    searchParams.fReturnConnected = TRUE;
    searchParams.fReturnUnknown = FALSE;
    searchParams.fIssueInquiry = FALSE;
    searchParams.cTimeoutMultiplier = 1;
    searchParams.hRadio = nullptr;

    BLUETOOTH_DEVICE_INFO devInfo = {};
    devInfo.dwSize = sizeof(BLUETOOTH_DEVICE_INFO);

    HBLUETOOTH_DEVICE_FIND hFind = BluetoothFindFirstDevice(&searchParams, &devInfo);
    if (hFind) {
        do {
            BluetoothDeviceInfo info;
            const auto &b = devInfo.Address.rgBytes;
            info.id = QString("%1:%2:%3:%4:%5:%6")
                          .arg(b[5], 2, 16, QLatin1Char('0'))
                          .arg(b[4], 2, 16, QLatin1Char('0'))
                          .arg(b[3], 2, 16, QLatin1Char('0'))
                          .arg(b[2], 2, 16, QLatin1Char('0'))
                          .arg(b[1], 2, 16, QLatin1Char('0'))
                          .arg(b[0], 2, 16, QLatin1Char('0'))
                          .toUpper();

            info.name = QString::fromWCharArray(devInfo.szName);
            if (info.name.isEmpty()) {
                info.name = info.id;
            }

            info.connected = (devInfo.fConnected == TRUE);
            info.kind = guessKind(info.name);

            if (m_batteryReader) {
                info.batteryPercent = m_batteryReader->readBatteryPercent(info.id, info.name);
            }

            seenMacs.insert(normalizeHex(info.id));
            devices.push_back(info);
        } while (BluetoothFindNextDevice(hFind, &devInfo));

        BluetoothFindDeviceClose(hFind);
    }

    // 2. Bluetooth LE (PnP / SetupAPI)
    struct BleAgg {
        QString mac;
        QString bestName;
        int battery = -1;
    };
    QHash<QString, BleAgg> bleMap;

    HDEVINFO pnpInfo = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (pnpInfo != INVALID_HANDLE_VALUE) {
        SP_DEVINFO_DATA devData = {};
        devData.cbSize = sizeof(SP_DEVINFO_DATA);

        for (DWORD i = 0; SetupDiEnumDeviceInfo(pnpInfo, i, &devData); ++i) {
            wchar_t instBuf[512] = {};
            if (!SetupDiGetDeviceInstanceIdW(pnpInfo, &devData, instBuf, 512, nullptr)) {
                continue;
            }

            const QString instId = QString::fromWCharArray(instBuf);
            const QString instUpper = instId.toUpper();
            const bool isMainBle = instUpper.startsWith("BTHLE\\");
            const bool isSubBle = instUpper.startsWith("BTHLEDEVICE\\");

            if (!isMainBle && !isSubBle) {
                continue;
            }

            const QString mac = extractMacFromInstanceId(instId);
            if (mac.isEmpty()) {
                continue;
            }

            const QString cleanMac = normalizeHex(mac);
            BleAgg &agg = bleMap[cleanMac];
            agg.mac = mac;

            DEVPROPTYPE propType = 0;
            BYTE batteryVal = 0;
            DWORD req = 0;
            if (SetupDiGetDevicePropertyW(
                    pnpInfo,
                    &devData,
                    &DEVPKEY_Bluetooth_Battery_Mgr,
                    &propType,
                    &batteryVal,
                    sizeof(batteryVal),
                    &req,
                    0)
                && propType == DEVPROP_TYPE_BYTE
                && batteryVal <= 100) {
                agg.battery = static_cast<int>(batteryVal);
            }

            QString friendly = getStringProp(pnpInfo, devData, DEVPKEY_Device_FriendlyName);
            if (!friendly.isEmpty() && !isGenericBleServiceName(friendly)) {
                if (agg.bestName.isEmpty() || isMainBle) {
                    agg.bestName = friendly;
                }
            } else if (agg.bestName.isEmpty()) {
                QString desc = getStringProp(pnpInfo, devData, DEVPKEY_Device_DeviceDesc);
                if (!desc.isEmpty() && !isGenericBleServiceName(desc)) {
                    agg.bestName = desc;
                }
            }
        }

        SetupDiDestroyDeviceInfoList(pnpInfo);
    }

    for (auto it = bleMap.constBegin(); it != bleMap.constEnd(); ++it) {
        const QString &cleanMac = it.key();
        const BleAgg &agg = it.value();

        if (agg.bestName.isEmpty() && agg.battery < 0) {
            continue;
        }

        if (seenMacs.contains(cleanMac)) {
            if (agg.battery >= 0) {
                for (auto &existing : devices) {
                    if (normalizeHex(existing.id) == cleanMac && existing.batteryPercent < 0) {
                        existing.batteryPercent = agg.battery;
                        break;
                    }
                }
            }
            continue;
        }

        BluetoothDeviceInfo info;
        info.id = agg.mac;
        info.name = agg.bestName.isEmpty() ? agg.mac : agg.bestName;
        info.kind = guessKind(info.name);
        info.connected = true;
        info.batteryPercent = agg.battery;

        seenMacs.insert(cleanMac);
        devices.push_back(info);
    }

    return devices;
}