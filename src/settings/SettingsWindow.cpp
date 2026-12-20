#include "settings/SettingsWindow.h"

#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QUuid>
#include <QVBoxLayout>

static constexpr const char *kRunRegPath =
    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static constexpr const char *kAppRunKey = "BlueBat";

SettingsWindow::SettingsWindow(QWidget *parent)
    : QDialog(parent)
{
    setMinimumSize(500, 740);

    setupUI();
    loadSettings();
    applyLanguage();
}

void SettingsWindow::setupUI()
{
    auto *root = new QVBoxLayout(this);

    m_generalTitle = new QLabel(this);
    root->addWidget(m_generalTitle);

    auto *langRow = new QHBoxLayout();
    m_langLabel = new QLabel(this);
    m_langCombo = new QComboBox(this);
    m_langCombo->addItem("English", "en");
    m_langCombo->addItem("Polski", "pl");
    langRow->addWidget(m_langLabel);
    langRow->addWidget(m_langCombo);
    langRow->addStretch();
    root->addLayout(langRow);

    m_autostartCheck = new QCheckBox(this);
    m_onlyConnectedCheck = new QCheckBox(this);
    root->addWidget(m_autostartCheck);
    root->addWidget(m_onlyConnectedCheck);

    auto *intervalRow = new QHBoxLayout();
    m_intervalLabel = new QLabel(this);
    m_intervalSpin = new QSpinBox(this);
    m_intervalSpin->setRange(5, 300);
    m_intervalSpin->setValue(15);
    intervalRow->addWidget(m_intervalLabel);
    intervalRow->addWidget(m_intervalSpin);
    intervalRow->addStretch();
    root->addLayout(intervalRow);

    auto *colorRow = new QHBoxLayout();
    m_colorLabel = new QLabel(this);
    m_colorBtn = new QPushButton(this);
    m_colorBtn->setFixedWidth(96);
    colorRow->addWidget(m_colorLabel);
    colorRow->addWidget(m_colorBtn);
    colorRow->addStretch();
    root->addLayout(colorRow);

    auto *textRow = new QHBoxLayout();
    m_textColorLabel = new QLabel(this);
    m_textColorBtn = new QPushButton(this);
    m_textColorBtn->setFixedWidth(96);
    m_fontSizeLabel = new QLabel(this);
    m_fontSizeSpin = new QSpinBox(this);
    m_fontSizeSpin->setRange(7, 16);
    m_fontSizeSpin->setSuffix(" px");
    m_fontSizeSpin->setValue(10);
    textRow->addWidget(m_textColorLabel);
    textRow->addWidget(m_textColorBtn);
    textRow->addSpacing(12);
    textRow->addWidget(m_fontSizeLabel);
    textRow->addWidget(m_fontSizeSpin);
    textRow->addStretch();
    root->addLayout(textRow);

    auto *batStyleRow = new QHBoxLayout();
    m_batteryStyleLabel = new QLabel(this);
    m_batteryStyleCombo = new QComboBox(this);
    m_batteryStyleCombo->addItem("", "numbers");
    m_batteryStyleCombo->addItem("", "icon_colored");
    m_batteryStyleCombo->addItem("", "icon_single");
    m_batteryColorLabel = new QLabel(this);
    m_batteryColorBtn = new QPushButton(this);
    m_batteryColorBtn->setFixedWidth(96);
    batStyleRow->addWidget(m_batteryStyleLabel);
    batStyleRow->addWidget(m_batteryStyleCombo);
    batStyleRow->addSpacing(12);
    batStyleRow->addWidget(m_batteryColorLabel);
    batStyleRow->addWidget(m_batteryColorBtn);
    batStyleRow->addStretch();
    root->addLayout(batStyleRow);

    root->addSpacing(8);
    m_devicesTitle = new QLabel(this);
    root->addWidget(m_devicesTitle);

    m_devicesChecklist = new QListWidget(this);
    m_devicesChecklist->setMinimumHeight(130);
    root->addWidget(m_devicesChecklist, 1);

    root->addSpacing(8);
    m_customTitle = new QLabel(this);
    root->addWidget(m_customTitle);

    auto *customFormRow = new QHBoxLayout();
    m_customNameEdit = new QLineEdit(this);

    m_customKindCombo = new QComboBox(this);
    m_customKindCombo->addItem("", static_cast<int>(DeviceKind::Headphones));
    m_customKindCombo->addItem("", static_cast<int>(DeviceKind::Mouse));
    m_customKindCombo->addItem("", static_cast<int>(DeviceKind::Keyboard));
    m_customKindCombo->addItem("", static_cast<int>(DeviceKind::Gamepad));
    m_customKindCombo->addItem("", static_cast<int>(DeviceKind::Other));

    m_customBatterySpin = new QSpinBox(this);
    m_customBatterySpin->setRange(-1, 100);
    m_customBatterySpin->setSuffix("%");
    m_customBatterySpin->setValue(80);

    m_customConnectedCheck = new QCheckBox(this);
    m_customConnectedCheck->setChecked(true);

    m_addCustomBtn = new QPushButton(this);

    customFormRow->addWidget(m_customNameEdit, 1);
    customFormRow->addWidget(m_customKindCombo);
    customFormRow->addWidget(m_customBatterySpin);
    customFormRow->addWidget(m_customConnectedCheck);
    customFormRow->addWidget(m_addCustomBtn);
    root->addLayout(customFormRow);

    m_customList = new QListWidget(this);
    m_customList->setMaximumHeight(95);
    root->addWidget(m_customList);

    auto *customActionsRow = new QHBoxLayout();
    m_removeCustomBtn = new QPushButton(this);
    m_resetOrderBtn = new QPushButton(this);
    customActionsRow->addWidget(m_removeCustomBtn);
    customActionsRow->addWidget(m_resetOrderBtn);
    customActionsRow->addStretch();
    root->addLayout(customActionsRow);

    root->addSpacing(8);
    m_blockedTitle = new QLabel(this);
    root->addWidget(m_blockedTitle);

    m_blockedList = new QListWidget(this);
    m_blockedList->setMaximumHeight(95);
    root->addWidget(m_blockedList);

    auto *btnRow = new QHBoxLayout();
    m_unblockBtn = new QPushButton(this);
    m_refreshBtn = new QPushButton(this);
    m_closeBtn = new QPushButton(this);
    btnRow->addWidget(m_unblockBtn);
    btnRow->addWidget(m_refreshBtn);
    btnRow->addStretch();
    btnRow->addWidget(m_closeBtn);
    root->addLayout(btnRow);

    connect(m_devicesChecklist, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        if (m_rebuildingChecklist || !item) return;

        const QString id = item->data(Qt::UserRole).toString();
        if (id.isEmpty()) return;

        if (item->checkState() == Qt::Checked) {
            m_blockedIds.remove(id);
        } else {
            m_blockedIds.insert(id);
        }

        saveSettings();
        rebuildBlockedList();
        emit settingsChanged();
    });

    connect(m_langCombo, &QComboBox::currentIndexChanged, this, [this](int) {
        m_language = m_langCombo->currentData().toString();
        applyLanguage();
        saveSettings();
        emit settingsChanged();
    });

    connect(m_autostartCheck, &QCheckBox::toggled, this, [this](bool checked) {
        setAutostartEnabled(checked);
    });

    connect(m_onlyConnectedCheck, &QCheckBox::toggled, this, [this](bool) {
        saveSettings();
        emit settingsChanged();
    });

    connect(m_intervalSpin, &QSpinBox::valueChanged, this, [this](int) {
        saveSettings();
        emit settingsChanged();
    });

    connect(m_fontSizeSpin, &QSpinBox::valueChanged, this, [this](int val) {
        m_fontSize = val;
        saveSettings();
        emit settingsChanged();
    });

    connect(m_batteryStyleCombo, &QComboBox::currentIndexChanged, this, [this](int) {
        m_batteryStyle = m_batteryStyleCombo->currentData().toString();
        saveSettings();
        emit settingsChanged();
    });

    connect(m_colorBtn, &QPushButton::clicked, this, [this]() {
        const bool en = (m_language == "en");
        const QColor chosen = QColorDialog::getColor(
            QColor(m_iconColor), this, en ? "Choose device SVG color" : "Wybierz kolor ikon urządzeń SVG"
        );
        if (!chosen.isValid()) return;
        m_iconColor = chosen.name(QColor::HexRgb).toUpper();
        updateColorButtonStyle(m_colorBtn, m_iconColor);
        saveSettings();
        emit settingsChanged();
    });

    connect(m_textColorBtn, &QPushButton::clicked, this, [this]() {
        const bool en = (m_language == "en");
        const QColor chosen = QColorDialog::getColor(
            QColor(m_textColor), this, en ? "Choose font color" : "Wybierz kolor czcionki"
        );
        if (!chosen.isValid()) return;
        m_textColor = chosen.name(QColor::HexRgb).toUpper();
        updateColorButtonStyle(m_textColorBtn, m_textColor);
        saveSettings();
        emit settingsChanged();
    });

    connect(m_batteryColorBtn, &QPushButton::clicked, this, [this]() {
        const bool en = (m_language == "en");
        const QColor chosen = QColorDialog::getColor(
            QColor(m_batteryIconColor), this, en ? "Choose battery SVG color" : "Wybierz kolor ikon baterii SVG"
        );
        if (!chosen.isValid()) return;
        m_batteryIconColor = chosen.name(QColor::HexRgb).toUpper();
        updateColorButtonStyle(m_batteryColorBtn, m_batteryIconColor);
        saveSettings();
        emit settingsChanged();
    });

    connect(m_addCustomBtn, &QPushButton::clicked, this, [this]() {
        const QString name = m_customNameEdit->text().trimmed();
        if (name.isEmpty()) return;

        BluetoothDeviceInfo dev;
        dev.id = "MANUAL:" + QUuid::createUuid().toString(QUuid::WithoutBraces);
        dev.name = name;
        dev.kind = static_cast<DeviceKind>(m_customKindCombo->currentData().toInt());
        dev.batteryPercent = m_customBatterySpin->value();
        dev.connected = m_customConnectedCheck->isChecked();
        dev.isCustom = true;

        m_customDevices.push_back(dev);
        m_customNameEdit->clear();
        saveSettings();
        rebuildCustomList();
        rebuildDeviceChecklist();
        emit settingsChanged();
    });

    connect(m_removeCustomBtn, &QPushButton::clicked, this, [this]() {
        auto *item = m_customList->currentItem();
        if (!item) return;
        const QString id = item->data(Qt::UserRole).toString();
        for (int i = 0; i < m_customDevices.size(); ++i) {
            if (m_customDevices[i].id == id) {
                m_customDevices.removeAt(i);
                break;
            }
        }
        m_blockedIds.remove(id);
        saveSettings();
        rebuildCustomList();
        rebuildDeviceChecklist();
        rebuildBlockedList();
        emit settingsChanged();
    });

    connect(m_resetOrderBtn, &QPushButton::clicked, this, &SettingsWindow::resetOrderRequested);

    connect(m_unblockBtn, &QPushButton::clicked, this, [this]() {
        auto *item = m_blockedList->currentItem();
        if (!item) return;
        unblockDevice(item->data(Qt::UserRole).toString());
    });

    connect(m_refreshBtn, &QPushButton::clicked, this, &SettingsWindow::refreshRequested);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::hide);
}

void SettingsWindow::applyLanguage()
{
    const bool en = (m_language == "en");

    setWindowTitle(en ? "BlueBat — Settings" : "BlueBat — Ustawienia");
    m_generalTitle->setText(en ? "<b>General & Appearance</b>" : "<b>Ogólne i wygląd</b>");
    m_langLabel->setText(en ? "Language:" : "Język:");
    m_autostartCheck->setText(en ? "Start with Windows (autostart)" : "Uruchamiaj z systemem Windows (autostart)");
    m_onlyConnectedCheck->setText(en ? "Show connected devices only" : "Pokazuj tylko połączone urządzenia");
    m_intervalLabel->setText(en ? "Battery refresh (seconds):" : "Odświeżanie baterii (sekundy):");
    m_colorLabel->setText(en ? "Device SVG color:" : "Kolor ikon urządzeń SVG:");
    m_textColorLabel->setText(en ? "Font color:" : "Kolor czcionki:");
    m_fontSizeLabel->setText(en ? "Font size:" : "Rozmiar:");
    m_batteryStyleLabel->setText(en ? "Battery style:" : "Styl baterii:");
    m_batteryColorLabel->setText(en ? "Battery SVG color:" : "Kolor baterii SVG:");

    m_batteryStyleCombo->setItemText(0, en ? "Numbers (%)" : "Liczby (%)");
    m_batteryStyleCombo->setItemText(1, en ? "Battery SVG (colored)" : "Ikona baterii (kolorowa)");
    m_batteryStyleCombo->setItemText(2, en ? "Battery SVG (single color)" : "Ikona baterii (jeden kolor)");

    m_devicesTitle->setText(
        en ? "<b>Devices on taskbar (checked = visible)</b>"
           : "<b>Urządzenia na pasku (zaznaczone = widoczne)</b>"
    );

    m_customTitle->setText(
        en ? "<b>Custom PC devices (max 3 items on taskbar)</b>"
           : "<b>Własne urządzenia powiązane z PC (pasek max 3 elementy)</b>"
    );
    m_customNameEdit->setPlaceholderText(en ? "e.g. DualSense PC / G Pro X" : "np. DualSense PC / G Pro X");

    m_customKindCombo->setItemText(0, en ? "Headphones" : "Słuchawki");
    m_customKindCombo->setItemText(1, en ? "Mouse" : "Mysz");
    m_customKindCombo->setItemText(2, en ? "Keyboard" : "Klawiatura");
    m_customKindCombo->setItemText(3, en ? "Gamepad" : "Pad");
    m_customKindCombo->setItemText(4, en ? "Other" : "Inne");

    m_customBatterySpin->setSpecialValueText(en ? "None" : "Brak");
    m_customConnectedCheck->setText(en ? "Connected" : "Połączone");
    m_addCustomBtn->setText(en ? "Add" : "Dodaj");
    m_removeCustomBtn->setText(en ? "Remove selected custom" : "Usuń zaznaczone własne");
    m_resetOrderBtn->setText(en ? "Reset taskbar order" : "Resetuj kolejność paska");

    m_blockedTitle->setText(en ? "<b>Blocked / hidden devices</b>" : "<b>Zablokowane / ukryte urządzenia</b>");
    m_unblockBtn->setText(en ? "Restore selected" : "Przywróć zaznaczone");
    m_refreshBtn->setText(en ? "Refresh now" : "Odśwież teraz");
    m_closeBtn->setText(en ? "Close" : "Zamknij");

    rebuildDeviceChecklist();
    rebuildCustomList();
    rebuildBlockedList();
}

void SettingsWindow::updateColorButtonStyle(QPushButton *btn, const QString &hex)
{
    if (!btn) return;
    btn->setText(hex);
    const QColor c(hex);
    const QString textColor = (c.lightness() > 140) ? "#111111" : "#FFFFFF";
    btn->setStyleSheet(
        QString("background-color: %1; color: %2; font-weight: bold; padding: 4px 8px; border-radius: 4px;")
            .arg(hex, textColor)
    );
}

void SettingsWindow::loadSettings()
{
    QSettings s("BlueBat", "BlueBat");

    m_language = s.value("language", "en").toString();
    if (m_language != "en" && m_language != "pl") {
        m_language = "en";
    }
    const int langIdx = m_langCombo->findData(m_language);
    if (langIdx >= 0) {
        m_langCombo->blockSignals(true);
        m_langCombo->setCurrentIndex(langIdx);
        m_langCombo->blockSignals(false);
    }

    const QStringList list = s.value("blockedIds").toStringList();
    m_blockedIds = QSet<QString>(list.begin(), list.end());

    m_onlyConnectedCheck->setChecked(s.value("showOnlyConnected", false).toBool());
    m_intervalSpin->setValue(s.value("pollIntervalSec", 15).toInt());
    m_autostartCheck->setChecked(isAutostartEnabled());

    m_iconColor = s.value("iconColor", "#FFFFFF").toString().toUpper();
    if (!QColor(m_iconColor).isValid()) m_iconColor = "#FFFFFF";
    updateColorButtonStyle(m_colorBtn, m_iconColor);

    m_textColor = s.value("textColor", "#FFFFFF").toString().toUpper();
    if (!QColor(m_textColor).isValid()) m_textColor = "#FFFFFF";
    updateColorButtonStyle(m_textColorBtn, m_textColor);

    m_batteryIconColor = s.value("batteryIconColor", "#FFFFFF").toString().toUpper();
    if (!QColor(m_batteryIconColor).isValid()) m_batteryIconColor = "#FFFFFF";
    updateColorButtonStyle(m_batteryColorBtn, m_batteryIconColor);

    m_fontSize = s.value("fontSize", 10).toInt();
    m_fontSizeSpin->blockSignals(true);
    m_fontSizeSpin->setValue(m_fontSize);
    m_fontSizeSpin->blockSignals(false);

    m_batteryStyle = s.value("batteryStyle", "numbers").toString();
    const int styleIdx = m_batteryStyleCombo->findData(m_batteryStyle);
    if (styleIdx >= 0) {
        m_batteryStyleCombo->blockSignals(true);
        m_batteryStyleCombo->setCurrentIndex(styleIdx);
        m_batteryStyleCombo->blockSignals(false);
    }

    m_customDevices.clear();
    const int size = s.beginReadArray("customDevices");
    for (int i = 0; i < size; ++i) {
        s.setArrayIndex(i);
        BluetoothDeviceInfo dev;
        dev.id = s.value("id").toString();
        dev.name = s.value("name").toString();
        dev.kind = static_cast<DeviceKind>(s.value("kind", static_cast<int>(DeviceKind::Other)).toInt());
        dev.batteryPercent = s.value("battery", -1).toInt();
        dev.connected = s.value("connected", true).toBool();
        dev.isCustom = true;
        if (!dev.id.isEmpty() && !dev.name.isEmpty()) {
            m_customDevices.push_back(dev);
        }
    }
    s.endArray();
}

void SettingsWindow::saveSettings()
{
    QSettings s("BlueBat", "BlueBat");
    s.setValue("language", m_language);
    s.setValue("blockedIds", QStringList(m_blockedIds.begin(), m_blockedIds.end()));
    s.setValue("showOnlyConnected", m_onlyConnectedCheck->isChecked());
    s.setValue("pollIntervalSec", m_intervalSpin->value());
    s.setValue("iconColor", m_iconColor);
    s.setValue("textColor", m_textColor);
    s.setValue("batteryIconColor", m_batteryIconColor);
    s.setValue("fontSize", m_fontSize);
    s.setValue("batteryStyle", m_batteryStyle);

    s.beginWriteArray("customDevices");
    for (int i = 0; i < m_customDevices.size(); ++i) {
        s.setArrayIndex(i);
        const auto &dev = m_customDevices[i];
        s.setValue("id", dev.id);
        s.setValue("name", dev.name);
        s.setValue("kind", static_cast<int>(dev.kind));
        s.setValue("battery", dev.batteryPercent);
        s.setValue("connected", dev.connected);
    }
    s.endArray();
    s.sync();
}

void SettingsWindow::updateKnownDevices(const QVector<BluetoothDeviceInfo> &devices)
{
    m_knownDevices = devices;
    rebuildDeviceChecklist();
    rebuildBlockedList();
}

void SettingsWindow::rebuildDeviceChecklist()
{
    if (!m_devicesChecklist) return;

    const bool en = (m_language == "en");
    m_rebuildingChecklist = true;
    m_devicesChecklist->clear();

    QVector<BluetoothDeviceInfo> all = m_knownDevices;
    all.append(m_customDevices);

    for (const auto &dev : all) {
        const QString bat = (dev.batteryPercent >= 0)
            ? QString("%1%").arg(dev.batteryPercent)
            : QString("—");
        const QString tag = dev.isCustom
            ? QString("PC")
            : (dev.connected ? (en ? "connected" : "połączono") : QString("offline"));

        const QString label = QString("%1  [%2, %3]").arg(dev.name, bat, tag);
        auto *item = new QListWidgetItem(label, m_devicesChecklist);
        item->setData(Qt::UserRole, dev.id);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(m_blockedIds.contains(dev.id) ? Qt::Unchecked : Qt::Checked);
    }

    m_rebuildingChecklist = false;
}

void SettingsWindow::rebuildCustomList()
{
    if (!m_customList) return;
    const bool en = (m_language == "en");

    m_customList->clear();
    for (const auto &dev : m_customDevices) {
        const QString bat = (dev.batteryPercent >= 0)
            ? QString("%1%").arg(dev.batteryPercent)
            : (en ? QString("none") : QString("brak"));
        const QString label = QString("%1 — %2 (%3)")
                                .arg(dev.name, bat, dev.connected ? "PC" : "offline");
        auto *item = new QListWidgetItem(label, m_customList);
        item->setData(Qt::UserRole, dev.id);
    }
}

void SettingsWindow::rebuildBlockedList()
{
    if (!m_blockedList) return;
    m_blockedList->clear();
    for (const QString &id : m_blockedIds) {
        QString label = id;
        for (const auto &dev : m_knownDevices) {
            if (dev.id == id) {
                label = QString("%1 (%2)").arg(dev.name, dev.id);
                break;
            }
        }
        for (const auto &dev : m_customDevices) {
            if (dev.id == id) {
                label = QString("%1 (PC)").arg(dev.name);
                break;
            }
        }
        auto *item = new QListWidgetItem(label, m_blockedList);
        item->setData(Qt::UserRole, id);
    }
}

QSet<QString> SettingsWindow::blockedIds() const { return m_blockedIds; }
QVector<BluetoothDeviceInfo> SettingsWindow::customDevices() const { return m_customDevices; }
bool SettingsWindow::showOnlyConnected() const { return m_onlyConnectedCheck->isChecked(); }
int SettingsWindow::pollIntervalSeconds() const { return m_intervalSpin->value(); }
QString SettingsWindow::iconColor() const { return m_iconColor; }
QString SettingsWindow::textColor() const { return m_textColor; }
int SettingsWindow::fontSize() const { return m_fontSize; }
QString SettingsWindow::batteryStyle() const { return m_batteryStyle; }
QString SettingsWindow::batteryIconColor() const { return m_batteryIconColor; }
QString SettingsWindow::language() const { return m_language; }

void SettingsWindow::blockDevice(const QString &id, const QString & /*displayName*/)
{
    if (id.isEmpty()) return;
    m_blockedIds.insert(id);
    saveSettings();
    rebuildDeviceChecklist();
    rebuildBlockedList();
    emit settingsChanged();
}

void SettingsWindow::unblockDevice(const QString &id)
{
    if (!m_blockedIds.remove(id)) return;
    saveSettings();
    rebuildDeviceChecklist();
    rebuildBlockedList();
    emit settingsChanged();
}

bool SettingsWindow::isAutostartEnabled() const
{
    QSettings reg(kRunRegPath, QSettings::NativeFormat);
    return reg.contains(kAppRunKey);
}

void SettingsWindow::setAutostartEnabled(bool enabled)
{
    QSettings reg(kRunRegPath, QSettings::NativeFormat);
    if (enabled) {
        const QString exePath = QDir::toNativeSeparators(QApplication::applicationFilePath());
        reg.setValue(kAppRunKey, QString("\"%1\"").arg(exePath));
    } else {
        reg.remove(kAppRunKey);
    }
    reg.sync();
}