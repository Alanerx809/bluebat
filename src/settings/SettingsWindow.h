#pragma once

#include "bluetooth/DeviceTypes.h"

#include <QDialog>
#include <QSet>
#include <QStringList>
#include <QVector>

class QListWidget;
class QListWidgetItem;
class QCheckBox;
class QSpinBox;
class QLineEdit;
class QComboBox;
class QPushButton;
class QLabel;

class SettingsWindow : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsWindow(QWidget *parent = nullptr);

    void updateKnownDevices(const QVector<BluetoothDeviceInfo> &devices);

    QSet<QString> blockedIds() const;
    QVector<BluetoothDeviceInfo> customDevices() const;
    bool showOnlyConnected() const;
    int pollIntervalSeconds() const;
    QString iconColor() const;
    QString textColor() const;
    int fontSize() const;
    QString batteryStyle() const;      // "numbers", "icon_colored", "icon_single"
    QString batteryIconColor() const;
    QString language() const;          // "en" lub "pl"

    void blockDevice(const QString &id, const QString &displayName = {});
    void unblockDevice(const QString &id);

signals:
    void settingsChanged();
    void refreshRequested();
    void resetOrderRequested();

private:
    void setupUI();
    void applyLanguage();
    void loadSettings();
    void saveSettings();
    void rebuildDeviceChecklist();
    void rebuildCustomList();
    void rebuildBlockedList();
    void updateColorButtonStyle(QPushButton *btn, const QString &hex);
    bool isAutostartEnabled() const;
    void setAutostartEnabled(bool enabled);

    QSet<QString> m_blockedIds;
    QVector<BluetoothDeviceInfo> m_knownDevices;
    QVector<BluetoothDeviceInfo> m_customDevices;
    QString m_iconColor = QStringLiteral("#FFFFFF");
    QString m_textColor = QStringLiteral("#FFFFFF");
    QString m_batteryIconColor = QStringLiteral("#FFFFFF");
    QString m_batteryStyle = QStringLiteral("numbers");
    int m_fontSize = 10;
    QString m_language = QStringLiteral("en");

    bool m_rebuildingChecklist = false;

    QLabel *m_generalTitle = nullptr;
    QLabel *m_langLabel = nullptr;
    QLabel *m_intervalLabel = nullptr;
    QLabel *m_colorLabel = nullptr;
    QLabel *m_textColorLabel = nullptr;
    QLabel *m_fontSizeLabel = nullptr;
    QLabel *m_batteryStyleLabel = nullptr;
    QLabel *m_batteryColorLabel = nullptr;
    QLabel *m_devicesTitle = nullptr;
    QLabel *m_customTitle = nullptr;
    QLabel *m_blockedTitle = nullptr;

    QComboBox *m_langCombo = nullptr;
    QComboBox *m_batteryStyleCombo = nullptr;
    QListWidget *m_devicesChecklist = nullptr;
    QListWidget *m_blockedList = nullptr;
    QListWidget *m_customList = nullptr;
    QCheckBox *m_onlyConnectedCheck = nullptr;
    QCheckBox *m_autostartCheck = nullptr;
    QSpinBox *m_intervalSpin = nullptr;
    QSpinBox *m_fontSizeSpin = nullptr;
    QPushButton *m_colorBtn = nullptr;
    QPushButton *m_textColorBtn = nullptr;
    QPushButton *m_batteryColorBtn = nullptr;

    QLineEdit *m_customNameEdit = nullptr;
    QComboBox *m_customKindCombo = nullptr;
    QSpinBox *m_customBatterySpin = nullptr;
    QCheckBox *m_customConnectedCheck = nullptr;
    QPushButton *m_addCustomBtn = nullptr;
    QPushButton *m_removeCustomBtn = nullptr;
    QPushButton *m_resetOrderBtn = nullptr;
    QPushButton *m_unblockBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
};