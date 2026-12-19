#pragma once

#include "BluetoothMonitor.h"
#include "Config.h"
#include "HotspotController.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>

// Glue between Main.qml and the rest: lists paired Bluetooth devices, edits
// the config file, installs/starts/stops the systemd user service and shows
// the live hotspot state.
class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int offDelaySeconds READ offDelaySeconds WRITE setOffDelaySeconds NOTIFY configChanged)
    Q_PROPERTY(bool onlyDisableIfEnabledByUs READ onlyDisableIfEnabledByUs WRITE setOnlyDisableIfEnabledByUs NOTIFY configChanged)
    Q_PROPERTY(bool serviceEnabled READ serviceEnabled NOTIFY serviceChanged)
    Q_PROPERTY(bool serviceActive READ serviceActive NOTIFY serviceChanged)
    Q_PROPERTY(bool hotspotKnown READ hotspotKnown NOTIFY hotspotChanged)
    Q_PROPERTY(bool hotspotEnabled READ hotspotEnabled NOTIFY hotspotChanged)
    Q_PROPERTY(bool hotspotStored READ hotspotStored NOTIFY hotspotChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit Backend(QObject *parent = nullptr);

    QVariantList devices() const;
    int offDelaySeconds() const { return m_config.offDelaySeconds; }
    void setOffDelaySeconds(int s);
    bool onlyDisableIfEnabledByUs() const { return m_config.onlyDisableIfEnabledByUs; }
    void setOnlyDisableIfEnabledByUs(bool v);
    bool serviceEnabled() const { return m_serviceEnabled; }
    bool serviceActive() const { return m_serviceActive; }
    bool hotspotKnown() const { return m_hotspot.available(); }
    bool hotspotEnabled() const { return m_hotspot.enabled(); }
    bool hotspotStored() const { return m_hotspot.stored(); }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void setWatched(const QString &address, bool watched);
    Q_INVOKABLE void setServiceEnabled(bool enabled);
    Q_INVOKABLE void refreshService();

Q_SIGNALS:
    void devicesChanged();
    void configChanged();
    void serviceChanged();
    void hotspotChanged();
    void lastErrorChanged();

private:
    void scheduleSave();
    void saveNow();
    bool installUnit();
    bool systemctl(const QStringList &args, QString *out = nullptr);
    void setError(const QString &e);

    Config m_config;
    BluetoothMonitor m_bt;
    HotspotController m_hotspot;
    QTimer m_saveTimer;
    QTimer m_pollTimer;
    bool m_serviceEnabled = false;
    bool m_serviceActive = false;
    QString m_lastError;
};
