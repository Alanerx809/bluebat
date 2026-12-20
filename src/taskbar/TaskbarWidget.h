#pragma once

#include "bluetooth/DeviceTypes.h"

#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QWidget>

class QLabel;

class TaskbarWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TaskbarWidget(QWidget *parent = nullptr);
    ~TaskbarWidget() override;

    void setIconColor(const QString &hexColor);
    void setTextColor(const QString &hexColor);
    void setFontSize(int px);
    void setBatteryStyle(const QString &style); // "numbers", "icon_colored", "icon_single"
    void setBatteryIconColor(const QString &hexColor);
    void setLanguage(const QString &langCode); // "en" lub "pl"

    void updateDevices(
        const QVector<BluetoothDeviceInfo> &devices,
        const QSet<QString> &blockedIds,
        bool onlyConnected
    );

    void resetOrder();
    void raiseAboveTaskbar();
    void refreshPosition();

signals:
    void openSettingsRequested();
    void blockDeviceRequested(const QString &deviceId, const QString &deviceName);

protected:
    void showEvent(QShowEvent *event) override;
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    void setupUI();
    void setupHoverLabel();
    void showHoverLabel(const QString &name, const QPoint &anchorGlobalPos, bool visible);
    void positionOnTaskbar();
    void reorderDevice(QWidget *device, const QPoint &globalPos);
    void applyWin32OverlayStyles();
    void saveOrder();
    void loadOrder();

    QTimer *syncTimer = nullptr;
    QLabel *m_hoverLabel = nullptr;
    QStringList m_deviceOrder;
    QString m_iconColor = QStringLiteral("#FFFFFF");
    QString m_textColor = QStringLiteral("#FFFFFF");
    QString m_batteryStyle = QStringLiteral("numbers");
    QString m_batteryIconColor = QStringLiteral("#FFFFFF");
    int m_fontSize = 10;
    QString m_language = QStringLiteral("en");
};