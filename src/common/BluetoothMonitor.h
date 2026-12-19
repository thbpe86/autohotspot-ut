#pragma once

#include <QDBusMessage>
#include <QHash>
#include <QObject>
#include <QStringList>

class QDBusServiceWatcher;
class QDBusPendingCallWatcher;

struct BtDevice
{
    QString path;
    QString address; // upper case MAC
    QString name;
    bool paired = false;
    bool connected = false;
};

// Follows the BlueZ devices on the system bus and reports whether any of the
// watched MAC addresses is connected. If bluetoothd goes away or Bluetooth is
// switched off, every device counts as disconnected.
class BluetoothMonitor : public QObject
{
    Q_OBJECT
public:
    explicit BluetoothMonitor(QObject *parent = nullptr);

    void setWatched(const QStringList &macs);
    void start();

    QList<BtDevice> devices() const;      // all known devices, sorted by name
    bool anyWatchedConnected() const { return m_anyWatchedConnected; }
    QStringList connectedWatchedNames() const;

Q_SIGNALS:
    void anyWatchedConnectedChanged(bool anyConnected);
    void devicesChanged();

private Q_SLOTS:
    void onPropertiesChanged(const QDBusMessage &msg);
    void onInterfacesAdded(const QDBusMessage &msg);
    void onInterfacesRemoved(const QDBusMessage &msg);
    void onManagedObjects(QDBusPendingCallWatcher *call);

private:
    void resync();
    void clearAll();
    void recompute();
    static BtDevice deviceFromProps(const QString &path, const QVariantMap &props);

    QDBusServiceWatcher *m_watcher = nullptr;
    QHash<QString, BtDevice> m_devices; // by object path
    QStringList m_watched;
    bool m_anyWatchedConnected = false;
};
