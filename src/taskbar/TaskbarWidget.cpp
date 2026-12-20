#include "taskbar/TaskbarWidget.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <QAction>
#include <QApplication>
#include <QColor>
#include <QEnterEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMetaObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QSettings>
#include <QStyle>
#include <QSvgRenderer>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <utility>

namespace {

constexpr int kMaxTaskbarItems = 3;

BOOL CALLBACK findTrayWindow(HWND hwnd, LPARAM lParam)
{
    wchar_t className[256];
    if (GetClassNameW(hwnd, className, 256) > 0) {
        if (wcscmp(className, L"TrayNotifyWnd") == 0) {
            *reinterpret_cast<HWND *>(lParam) = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

QPixmap renderTintedSvg(const QString &resourcePath, const QColor &tintColor, const QSize &size)
{
    QSvgRenderer renderer(resourcePath);
    if (!renderer.isValid()) {
        return {};
    }

    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    renderer.render(&painter);

    if (tintColor.isValid()) {
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(pixmap.rect(), tintColor);
    }

    return pixmap;
}

QPixmap iconForKind(DeviceKind kind, const QString &hexColor)
{
    QString resourcePath;
    QStyle::StandardPixmap fallback = QStyle::SP_ComputerIcon;

    switch (kind) {
    case DeviceKind::Headphones:
        resourcePath = ":/icons/headphones.svg";
        fallback = QStyle::SP_MediaVolume;
        break;
    case DeviceKind::Mouse:
        resourcePath = ":/icons/mouse.svg";
        fallback = QStyle::SP_ComputerIcon;
        break;
    case DeviceKind::Keyboard:
        resourcePath = ":/icons/keyboard.svg";
        fallback = QStyle::SP_FileDialogDetailedView;
        break;
    case DeviceKind::Gamepad:
        resourcePath = ":/icons/gamepad.svg";
        fallback = QStyle::SP_DriveCDIcon;
        break;
    default:
        resourcePath = ":/icons/device.svg";
        fallback = QStyle::SP_ComputerIcon;
        break;
    }

    QColor tint(hexColor);
    if (!tint.isValid()) tint = Qt::white;

    QPixmap pm = renderTintedSvg(resourcePath, tint, QSize(18, 18));
    if (!pm.isNull()) {
        return pm;
    }

    return QApplication::style()->standardIcon(fallback).pixmap(18, 18);
}

QPixmap batteryIconForPercent(int pct, const QString &styleMode, const QString &singleColorHex)
{
    QString path = ":/icons/battery-low.svg";
    if (pct >= 70) {
        path = ":/icons/battery-full.svg";
    } else if (pct >= 30) {
        path = ":/icons/battery-medium.svg";
    }

    QColor tint;
    if (styleMode == "icon_colored") {
        if (pct >= 70) {
            tint = QColor("#22C55E");
        } else if (pct >= 30) {
            tint = QColor("#EAB308");
        } else {
            tint = QColor("#EF4444");
        }
    } else {
        tint = QColor(singleColorHex);
        if (!tint.isValid()) tint = Qt::white;
    }

    return renderTintedSvg(path, tint, QSize(18, 11));
}

} // namespace

struct DeviceVisualConfig {
    QString iconColor = QStringLiteral("#FFFFFF");
    QString textColor = QStringLiteral("#FFFFFF");
    QString batteryStyle = QStringLiteral("numbers");
    QString batteryIconColor = QStringLiteral("#FFFFFF");
    int fontSize = 10;
    QString language = QStringLiteral("en");
};

class DeviceItem : public QWidget
{
public:
    using ReorderCallback = std::function<void(QWidget *, const QPoint &)>;
    using MenuClosedCallback = std::function<void()>;
    using OpenSettingsCallback = std::function<void()>;
    using BlockCallback = std::function<void(const QString &, const QString &)>;
    using HoverCallback = std::function<void(const QString &, const QPoint &, bool)>;

    DeviceItem(
        const BluetoothDeviceInfo &info,
        const DeviceVisualConfig &cfg,
        ReorderCallback reorderCb,
        MenuClosedCallback menuClosedCb,
        OpenSettingsCallback openSettingsCb,
        BlockCallback blockCb,
        HoverCallback hoverCb,
        QWidget *parent = nullptr
    )
        : QWidget(parent),
          m_id(info.id),
          m_name(info.name),
          m_language(cfg.language),
          reorderCallback(std::move(reorderCb)),
          menuClosedCallback(std::move(menuClosedCb)),
          openSettingsCallback(std::move(openSettingsCb)),
          blockCallback(std::move(blockCb)),
          hoverCallback(std::move(hoverCb))
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(3, 0, 3, 0);
        layout->setSpacing(1);
        setAttribute(Qt::WA_TransparentForMouseEvents, false);

        m_icon = new QLabel(this);
        m_icon->setPixmap(iconForKind(info.kind, cfg.iconColor));
        m_icon->setAlignment(Qt::AlignCenter);
        m_icon->setAttribute(Qt::WA_TransparentForMouseEvents);

        m_batteryWidget = new QLabel(this);
        m_batteryWidget->setAlignment(Qt::AlignCenter);
        m_batteryWidget->setAttribute(Qt::WA_TransparentForMouseEvents);

        layout->addWidget(m_icon);
        layout->addWidget(m_batteryWidget);

        setCursor(Qt::OpenHandCursor);
        setStyleSheet(
            "DeviceItem {"
            "background-color: transparent;"
            "border-radius: 6px;"
            "}"
            "DeviceItem:hover {"
            "background-color: rgba(255,255,255,45);"
            "}"
        );

        applyInfo(info, cfg);
    }

    QString deviceId() const { return m_id; }

    void applyInfo(const BluetoothDeviceInfo &info, const DeviceVisualConfig &cfg)
    {
        m_name = info.name;
        m_language = cfg.language;
        const bool en = (m_language == "en");

        const QString batteryText = (info.batteryPercent >= 0)
            ? QString("%1%").arg(info.batteryPercent)
            : QString("—");

        if (info.batteryPercent >= 0 && (cfg.batteryStyle == "icon_colored" || cfg.batteryStyle == "icon_single")) {
            QPixmap batPm = batteryIconForPercent(info.batteryPercent, cfg.batteryStyle, cfg.batteryIconColor);
            if (!batPm.isNull()) {
                m_batteryWidget->setStyleSheet(QString());
                m_batteryWidget->setPixmap(batPm);
            } else {
                m_batteryWidget->setPixmap(QPixmap());
                m_batteryWidget->setText(batteryText);
                m_batteryWidget->setStyleSheet(
                    QString("color: %1; font-size: %2px; font-weight: bold;")
                        .arg(cfg.textColor)
                        .arg(cfg.fontSize)
                );
            }
        } else {
            m_batteryWidget->setPixmap(QPixmap());
            m_batteryWidget->setText(batteryText);
            QColor txt(cfg.textColor);
            if (!txt.isValid()) txt = Qt::white;
            m_batteryWidget->setStyleSheet(
                QString("color: %1; font-size: %2px; font-weight: bold;")
                    .arg(txt.name(QColor::HexRgb))
                    .arg(cfg.fontSize)
            );
        }

        if (en) {
            setToolTip(QString("%1\nBattery: %2\nStatus: %3")
                           .arg(info.name, batteryText, info.connected ? "Connected" : "Disconnected"));
        } else {
            setToolTip(QString("%1\nBateria: %2\nStatus: %3")
                           .arg(info.name, batteryText, info.connected ? "Połączono" : "Rozłączono"));
        }
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        if (hoverCallback) {
            hoverCallback(m_name, mapToGlobal(QPoint(width() / 2, 0)), true);
        }
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        if (hoverCallback) {
            hoverCallback(m_name, QPoint(), false);
        }
        QWidget::leaveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (hoverCallback) {
            hoverCallback(m_name, QPoint(), false);
        }

        if (event->button() == Qt::LeftButton) {
            dragStart = event->position().toPoint();
            setCursor(Qt::ClosedHandCursor);
            event->accept();
            return;
        }
        if (event->button() == Qt::RightButton) {
            event->accept();
            showDeviceMenu(event->globalPosition().toPoint());
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (event->buttons() & Qt::LeftButton) {
            QPoint current = event->position().toPoint();
            if ((current - dragStart).manhattanLength() >= QApplication::startDragDistance()) {
                if (reorderCallback) {
                    reorderCallback(this, event->globalPosition().toPoint());
                }
            }
            event->accept();
            return;
        }
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        setCursor(Qt::OpenHandCursor);
        QWidget::mouseReleaseEvent(event);
    }

    void showDeviceMenu(const QPoint &globalPos)
    {
        const bool en = (m_language == "en");

        QMenu menu;
        QAction *settings = menu.addAction(en ? "BlueBat Settings" : "Ustawienia BlueBat");
        QAction *block = menu.addAction(en ? "Ignore / block device" : "Ignoruj / zablokuj urządzenie");

        QAction *selected = menu.exec(globalPos);
        if (selected == settings && openSettingsCallback) {
            openSettingsCallback();
        } else if (selected == block && blockCallback) {
            blockCallback(m_id, m_name);
        }

        if (menuClosedCallback) {
            menuClosedCallback();
        }
    }

private:
    QString m_id;
    QString m_name;
    QString m_language;
    QLabel *m_icon = nullptr;
    QLabel *m_batteryWidget = nullptr;
    QPoint dragStart;

    ReorderCallback reorderCallback;
    MenuClosedCallback menuClosedCallback;
    OpenSettingsCallback openSettingsCallback;
    BlockCallback blockCallback;
    HoverCallback hoverCallback;
};

TaskbarWidget::TaskbarWidget(QWidget *parent)
    : QWidget(parent)
{
    setWindowFlags(
        Qt::Tool |
        Qt::FramelessWindowHint |
        Qt::WindowStaysOnTopHint |
        Qt::WindowDoesNotAcceptFocus
    );

    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TranslucentBackground);

    loadOrder();
    setupUI();
    setupHoverLabel();
    positionOnTaskbar();

    syncTimer = new QTimer(this);
    syncTimer->setInterval(1500);
    connect(syncTimer, &QTimer::timeout, this, [this]() {
        if (isVisible()) {
            positionOnTaskbar();
            raiseAboveTaskbar();
        }
    });
    syncTimer->start();
}

TaskbarWidget::~TaskbarWidget()
{
    delete m_hoverLabel;
}

void TaskbarWidget::setIconColor(const QString &hexColor)
{
    const QColor c(hexColor);
    m_iconColor = c.isValid() ? c.name(QColor::HexRgb).toUpper() : QStringLiteral("#FFFFFF");
}

void TaskbarWidget::setTextColor(const QString &hexColor)
{
    const QColor c(hexColor);
    m_textColor = c.isValid() ? c.name(QColor::HexRgb).toUpper() : QStringLiteral("#FFFFFF");
}

void TaskbarWidget::setFontSize(int px)
{
    m_fontSize = std::clamp(px, 7, 16);
}

void TaskbarWidget::setBatteryStyle(const QString &style)
{
    if (style == "icon_colored" || style == "icon_single" || style == "numbers") {
        m_batteryStyle = style;
    } else {
        m_batteryStyle = QStringLiteral("numbers");
    }
}

void TaskbarWidget::setBatteryIconColor(const QString &hexColor)
{
    const QColor c(hexColor);
    m_batteryIconColor = c.isValid() ? c.name(QColor::HexRgb).toUpper() : QStringLiteral("#FFFFFF");
}

void TaskbarWidget::setLanguage(const QString &langCode)
{
    m_language = (langCode == "en") ? QStringLiteral("en") : QStringLiteral("pl");
}

void TaskbarWidget::setupUI()
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 3, 8, 3);
    layout->setSpacing(5);

    setStyleSheet(
        "TaskbarWidget {"
        "background-color: rgba(35, 35, 35, 220);"
        "border-radius: 8px;"
        "}"
    );
}

void TaskbarWidget::setupHoverLabel()
{
    m_hoverLabel = new QLabel();
    m_hoverLabel->setWindowFlags(
        Qt::ToolTip |
        Qt::FramelessWindowHint |
        Qt::WindowStaysOnTopHint |
        Qt::WindowDoesNotAcceptFocus
    );
    m_hoverLabel->setAttribute(Qt::WA_ShowWithoutActivating);
    m_hoverLabel->setStyleSheet(
        "QLabel {"
        "background-color: rgba(30, 30, 30, 235);"
        "color: white;"
        "border: 1px solid rgba(255, 255, 255, 40);"
        "border-radius: 6px;"
        "padding: 4px 8px;"
        "font-size: 11px;"
        "}"
    );
    m_hoverLabel->hide();
}

void TaskbarWidget::showHoverLabel(const QString &name, const QPoint &anchorGlobalPos, bool visible)
{
    if (!m_hoverLabel) return;

    if (!visible || name.isEmpty()) {
        m_hoverLabel->hide();
        return;
    }

    m_hoverLabel->setText(name);
    m_hoverLabel->adjustSize();

    const int x = anchorGlobalPos.x() - m_hoverLabel->width() / 2;
    const int y = anchorGlobalPos.y() - m_hoverLabel->height() - 6;

    m_hoverLabel->move(x, y);
    m_hoverLabel->show();
    m_hoverLabel->raise();
}

void TaskbarWidget::updateDevices(
    const QVector<BluetoothDeviceInfo> &devices,
    const QSet<QString> &blockedIds,
    bool onlyConnected
)
{
    auto *layout = qobject_cast<QHBoxLayout *>(this->layout());
    if (!layout) return;

    showHoverLabel(QString(), QPoint(), false);

    QVector<BluetoothDeviceInfo> visible;
    for (const auto &dev : devices) {
        if (blockedIds.contains(dev.id)) continue;
        if (onlyConnected && !dev.connected) continue;
        visible.push_back(dev);
        if (!m_deviceOrder.contains(dev.id)) {
            m_deviceOrder.push_back(dev.id);
        }
    }

    std::sort(visible.begin(), visible.end(), [this](const auto &a, const auto &b) {
        return m_deviceOrder.indexOf(a.id) < m_deviceOrder.indexOf(b.id);
    });

    if (visible.size() > kMaxTaskbarItems) {
        visible.resize(kMaxTaskbarItems);
    }

    while (QLayoutItem *child = layout->takeAt(0)) {
        if (QWidget *w = child->widget()) {
            w->deleteLater();
        }
        delete child;
    }

    if (visible.isEmpty()) {
        hide();
        return;
    }

    auto onMenuClosed = [this]() {
        QMetaObject::invokeMethod(this, [this]() {
            refreshPosition();
            raiseAboveTaskbar();
        }, Qt::QueuedConnection);
    };

    DeviceVisualConfig cfg;
    cfg.iconColor = m_iconColor;
    cfg.textColor = m_textColor;
    cfg.batteryStyle = m_batteryStyle;
    cfg.batteryIconColor = m_batteryIconColor;
    cfg.fontSize = m_fontSize;
    cfg.language = m_language;

    for (const auto &info : visible) {
        auto *item = new DeviceItem(
            info,
            cfg,
            [this](QWidget *w, const QPoint &pos) { reorderDevice(w, pos); },
            onMenuClosed,
            [this]() { emit openSettingsRequested(); },
            [this](const QString &id, const QString &name) { emit blockDeviceRequested(id, name); },
            [this](const QString &name, const QPoint &anchorPos, bool enter) {
                showHoverLabel(name, anchorPos, enter);
            },
            this
        );
        layout->addWidget(item);
    }

    adjustSize();
    setFixedSize(sizeHint());
    show();
    positionOnTaskbar();
    raiseAboveTaskbar();
}

void TaskbarWidget::resetOrder()
{
    m_deviceOrder.clear();
    saveOrder();
}

void TaskbarWidget::applyWin32OverlayStyles()
{
    HWND hwnd = reinterpret_cast<HWND>(winId());
    if (!hwnd) return;

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    LONG_PTR desired = (exStyle | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)
                     & ~WS_EX_APPWINDOW;

    if (desired != exStyle) {
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, desired);
    }
}

void TaskbarWidget::raiseAboveTaskbar()
{
    HWND hwnd = reinterpret_cast<HWND>(winId());
    if (!hwnd) return;

    applyWin32OverlayStyles();
    SetWindowPos(
        hwnd,
        HWND_TOPMOST,
        0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER
    );
}

void TaskbarWidget::refreshPosition()
{
    positionOnTaskbar();
}

void TaskbarWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    raiseAboveTaskbar();
    positionOnTaskbar();
}

bool TaskbarWidget::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(eventType);
    auto *msg = static_cast<MSG *>(message);

    if (msg && (msg->message == WM_SETTINGCHANGE || msg->message == WM_DPICHANGED)) {
        QMetaObject::invokeMethod(this, [this]() {
            positionOnTaskbar();
            raiseAboveTaskbar();
        }, Qt::QueuedConnection);
    }

    return QWidget::nativeEvent(eventType, message, result);
}

void TaskbarWidget::reorderDevice(QWidget *device, const QPoint &globalPos)
{
    auto *layout = qobject_cast<QHBoxLayout *>(this->layout());
    if (!layout) return;

    QPoint localPos = mapFromGlobal(globalPos);
    QWidget *target = nullptr;

    for (int i = 0; i < layout->count(); ++i) {
        QWidget *widget = layout->itemAt(i)->widget();
        if (!widget || widget == device) continue;

        if (localPos.x() < widget->geometry().center().x()) {
            target = widget;
            break;
        }
    }

    layout->removeWidget(device);
    if (target) {
        layout->insertWidget(layout->indexOf(target), device);
    } else {
        layout->addWidget(device);
    }

    m_deviceOrder.clear();
    for (int i = 0; i < layout->count(); ++i) {
        if (auto *item = dynamic_cast<DeviceItem *>(layout->itemAt(i)->widget())) {
            m_deviceOrder.push_back(item->deviceId());
        }
    }
    saveOrder();
}

void TaskbarWidget::loadOrder()
{
    QSettings s("BlueBat", "BlueBat");
    m_deviceOrder = s.value("deviceOrder").toStringList();
}

void TaskbarWidget::saveOrder()
{
    QSettings s("BlueBat", "BlueBat");
    s.setValue("deviceOrder", m_deviceOrder);
    s.sync();
}

void TaskbarWidget::positionOnTaskbar()
{
    QScreen *screen = QApplication::primaryScreen();
    if (!screen) return;

    HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!taskbar) return;

    HWND tray = nullptr;
    EnumChildWindows(taskbar, findTrayWindow, reinterpret_cast<LPARAM>(&tray));
    if (!tray) return;

    RECT trayRect;
    if (!GetWindowRect(tray, &trayRect)) return;

    QRect screenGeometry = screen->geometry();
    qreal dpr = screen->devicePixelRatio();

    int x = screenGeometry.x()
        + static_cast<int>((trayRect.left - screenGeometry.x() * dpr) / dpr)
        - width() - 6;

    int y = screenGeometry.y()
        + static_cast<int>((trayRect.top - screenGeometry.y() * dpr) / dpr)
        + (static_cast<int>((trayRect.bottom - trayRect.top) / dpr) - height()) / 2;

    if (pos() != QPoint(x, y)) {
        move(x, y);
    }
}