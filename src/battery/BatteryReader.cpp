#include "battery/BatteryReader.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <setupapi.h>
#include <devguid.h>
#include <initguid.h>
#include <devpkey.h>
#include <hidsdi.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QTextStream>

// {104EA319-6EE2-4701-BD47-8DDBF425BBE5}, PID 2
DEFINE_DEVPROPKEY(DEVPKEY_Bluetooth_Battery_Custom,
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

} // namespace

void BatteryReader::writeDiagLog(const QString &line) const
{
    const QString logPath = QDir(QCoreApplication::applicationDirPath()).filePath("bluebattery_diag.log");
    QFile f(logPath);
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&f);
        out << QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") << " | " << line << "\n";
    }
}

int BatteryReader::readFromPnpBluetooth(const QString &cleanMac, QString &diagOut) const
{
    if (cleanMac.isEmpty()) {
        return -1;
    }

    HDEVINFO devInfo = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (devInfo == INVALID_HANDLE_VALUE) {
        return -1;
    }

    int found = -1;
    SP_DEVINFO_DATA devData = {};
    devData.cbSize = sizeof(SP_DEVINFO_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInfo(devInfo, i, &devData); ++i) {
        wchar_t instBuf[512] = {};
        if (!SetupDiGetDeviceInstanceIdW(devInfo, &devData, instBuf, 512, nullptr)) {
            continue;
        }
        const QString instNorm = normalizeHex(QString::fromWCharArray(instBuf));
        if (!instNorm.contains(cleanMac)) {
            continue;
        }

        DEVPROPTYPE propType = 0;
        BYTE val = 0;
        DWORD req = 0;
        if (SetupDiGetDevicePropertyW(
                devInfo,
                &devData,
                &DEVPKEY_Bluetooth_Battery_Custom,
                &propType,
                &val,
                sizeof(val),
                &req,
                0)
            && propType == DEVPROP_TYPE_BYTE
            && val <= 100) {
            found = static_cast<int>(val);
            const QString fname = getStringProp(devInfo, devData, DEVPKEY_Device_FriendlyName);
            diagOut = QString("PnP=%1%% (inst=%2, name=%3)").arg(found).arg(instNorm, fname);
            break;
        }
    }

    SetupDiDestroyDeviceInfoList(devInfo);
    return found;
}

int BatteryReader::readFromHid(const QString &cleanMac, const QString &lowerName, QString &diagOut) const
{
    GUID hidGuid = {};
    HidD_GetHidGuid(&hidGuid);

    HDEVINFO devInfo = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devInfo == INVALID_HANDLE_VALUE) {
        return -1;
    }

    int found = -1;
    SP_DEVICE_INTERFACE_DATA ifData = {};
    ifData.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(devInfo, nullptr, &hidGuid, i, &ifData); ++i) {
        DWORD req = 0;
        SetupDiGetDeviceInterfaceDetailW(devInfo, &ifData, nullptr, 0, &req, nullptr);
        if (req == 0) continue;

        QByteArray detailBuf(static_cast<int>(req), 0);
        auto *detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W *>(detailBuf.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

        SP_DEVINFO_DATA devData = {};
        devData.cbSize = sizeof(SP_DEVINFO_DATA);

        if (!SetupDiGetDeviceInterfaceDetailW(devInfo, &ifData, detail, req, nullptr, &devData)) {
            continue;
        }

        const QString pathNorm = normalizeHex(QString::fromWCharArray(detail->DevicePath));
        const QString fname = getStringProp(devInfo, devData, DEVPKEY_Device_FriendlyName).toLower();

        const bool macMatch = !cleanMac.isEmpty() && pathNorm.contains(cleanMac);
        const bool nameMatch = !lowerName.isEmpty() && !fname.isEmpty() && fname.contains(lowerName);
        if (!macMatch && !nameMatch) {
            continue;
        }

        HANDLE hDev = CreateFileW(
            detail->DevicePath,
            0,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr
        );
        if (hDev == INVALID_HANDLE_VALUE) {
            continue;
        }

        const BYTE reportIds[] = { 0x05, 0x04, 0x03, 0x02 };
        for (BYTE rid : reportIds) {
            BYTE buf[16] = {};
            buf[0] = rid;
            if (HidD_GetFeature(hDev, buf, sizeof(buf))) {
                if (buf[1] >= 1 && buf[1] <= 100 && macMatch) {
                    found = static_cast<int>(buf[1]);
                    diagOut = QString("HID_FEAT(id=0x%1)=%2%%").arg(rid, 2, 16, QLatin1Char('0')).arg(found);
                    break;
                }
            }
        }

        CloseHandle(hDev);
        if (found >= 0) {
            break;
        }
    }

    SetupDiDestroyDeviceInfoList(devInfo);
    return found;
}

BatteryReading BatteryReader::readBattery(const QString &bluetoothId, const QString &deviceName)
{
    const QString cleanMac = normalizeHex(bluetoothId);
    const QString lowerName = deviceName.toLower();

    QString diagPnp;
    int pnpVal = readFromPnpBluetooth(cleanMac, diagPnp);

    QString diagHid;
    int hidVal = (pnpVal < 0) ? readFromHid(cleanMac, lowerName, diagHid) : -1;

    BatteryReading out;
    if (pnpVal >= 0) {
        out.percent = pnpVal;
        out.source = BatterySource::PnpBluetooth;
        out.rawInfo = diagPnp;
        m_cache.insert(cleanMac, out);
    } else if (hidVal >= 0) {
        out.percent = hidVal;
        out.source = BatterySource::HidDevice;
        out.rawInfo = diagHid;
        m_cache.insert(cleanMac, out);
    } else if (!cleanMac.isEmpty() && m_cache.contains(cleanMac)) {
        out = m_cache.value(cleanMac);
        out.source = BatterySource::Cached;
        out.rawInfo = QString("CACHE(%1%%)").arg(out.percent);
    }

    writeDiagLog(QString("dev='%1' mac='%2' -> pct=%3 src=%4 info='%5'")
                     .arg(deviceName, cleanMac)
                     .arg(out.percent)
                     .arg(static_cast<int>(out.source))
                     .arg(out.rawInfo));

    return out;
}

int BatteryReader::readBatteryPercent(const QString &bluetoothId, const QString &deviceName)
{
    return readBattery(bluetoothId, deviceName).percent;
}