#include "BluetoothMonitor.h"
#include "Config.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDebug>
#include <algorithm>

namespace {
const QString BluezService = QStringLiteral("org.bluez");
const QString DeviceIface = QStringLiteral("org.bluez.Device1");
const QString PropsIface = QStringLiteral("org.freedesktop.DBus.Properties");
const QString ObjMgrIface = QStringLiteral("org.freedesktop.DBus.ObjectManager");

QVariantMap toVariantMap(const QVariant &v)
{
    if (v.canConvert<QDBusArgument>())
        return qdbus_cast<QVariantMap>(v.value<QDBusArgument>());
    return v.toMap();
}
} // namespace

BluetoothMonitor::BluetoothMonitor(QObject *parent)
    : QObject(parent)
{
}

void BluetoothMonitor::setWatched(const QStringList &macs)
{
    m_watched.clear();
    for (const QString &m : macs)
        m_watched << Config::normalizeMac(m);
    recompute();
}

void BluetoothMonitor::start()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qWarning() << "Cannot connect to the system bus:" << bus.lastError().message();
        return;
    }

    // Empty path = every object of org.bluez.
    bus.connect(BluezService, QString(), PropsIface, QStringLiteral("PropertiesChanged"),
                this, SLOT(onPropertiesChanged(QDBusMessage)));
    bus.connect(BluezService, QStringLiteral("/"), ObjMgrIface, QStringLiteral("InterfacesAdded"),
                this, SLOT(onInterfacesAdded(QDBusMessage)));
    bus.connect(BluezService, QStringLiteral("/"), ObjMgrIface, QStringLiteral("InterfacesRemoved"),
                this, SLOT(onInterfacesRemoved(QDBusMessage)));

    m_watcher = new QDBusServiceWatcher(BluezService, bus,
                                        QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(m_watcher, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        qInfo() << "bluetoothd appeared, reading devices";
        resync();
    });
    connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        qInfo() << "bluetoothd went away, treating all devices as disconnected";
        clearAll();
    });

    resync();
}

void BluetoothMonitor::resync()
{
    QDBusMessage msg = QDBusMessage::createMethodCall(BluezService, QStringLiteral("/"),
                                                      ObjMgrIface,
                                                      QStringLiteral("GetManagedObjects"));
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, &BluetoothMonitor::onManagedObjects);
}

void BluetoothMonitor::onManagedObjects(QDBusPendingCallWatcher *call)
{
    call->deleteLater();
    QDBusPendingReply<> reply = *call;
    if (reply.isError()) {
        qWarning() << "BlueZ GetManagedObjects failed:" << reply.error().message();
        clearAll();
        return;
    }

    QHash<QString, BtDevice> fresh;
    const QDBusArgument arg = reply.reply().arguments().value(0).value<QDBusArgument>();
    arg.beginMap();
    while (!arg.atEnd()) {
        QDBusObjectPath path;
        QMap<QString, QVariantMap> ifaces;
        arg.beginMapEntry();
        arg >> path >> ifaces;
        arg.endMapEntry();
        if (ifaces.contains(DeviceIface))
            fresh.insert(path.path(), deviceFromProps(path.path(), ifaces.value(DeviceIface)));
    }
    arg.endMap();

    m_devices = fresh;
    Q_EMIT devicesChanged();
    recompute();
}

BtDevice BluetoothMonitor::deviceFromProps(const QString &path, const QVariantMap &props)
{
    BtDevice d;
    d.path = path;
    d.address = Config::normalizeMac(props.value(QStringLiteral("Address")).toString());
    d.name = props.value(QStringLiteral("Alias"),
                         props.value(QStringLiteral("Name"), d.address)).toString();
    d.paired = props.value(QStringLiteral("Paired")).toBool();
    d.connected = props.value(QStringLiteral("Connected")).toBool();
    return d;
}

void BluetoothMonitor::onPropertiesChanged(const QDBusMessage &msg)
{
    const QList<QVariant> args = msg.arguments();
    if (args.size() < 2 || args.at(0).toString() != DeviceIface)
        return;

    auto it = m_devices.find(msg.path());
    if (it == m_devices.end()) {
        resync(); // device we have not seen yet
        return;
    }

    const QVariantMap changed = toVariantMap(args.at(1));
    bool touched = false;
    if (changed.contains(QStringLiteral("Connected"))) {
        it->connected = changed.value(QStringLiteral("Connected")).toBool();
        qInfo().noquote() << "Bluetooth" << it->name << it->address
                          << (it->connected ? "connected" : "disconnected");
        touched = true;
    }
    if (changed.contains(QStringLiteral("Paired"))) {
        it->paired = changed.value(QStringLiteral("Paired")).toBool();
        touched = true;
    }
    if (changed.contains(QStringLiteral("Alias"))) {
        it->name = changed.value(QStringLiteral("Alias")).toString();
        touched = true;
    }
    if (touched) {
        Q_EMIT devicesChanged();
        recompute();
    }
}

void BluetoothMonitor::onInterfacesAdded(const QDBusMessage &msg)
{
    const QList<QVariant> args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString path = args.at(0).value<QDBusObjectPath>().path();
    QMap<QString, QVariantMap> ifaces;
    args.at(1).value<QDBusArgument>() >> ifaces;
    if (!ifaces.contains(DeviceIface))
        return;
    m_devices.insert(path, deviceFromProps(path, ifaces.value(DeviceIface)));
    Q_EMIT devicesChanged();
    recompute();
}

void BluetoothMonitor::onInterfacesRemoved(const QDBusMessage &msg)
{
    const QList<QVariant> args = msg.arguments();
    if (args.size() < 2)
        return;
    const QString path = args.at(0).value<QDBusObjectPath>().path();
    const QStringList ifaces = args.at(1).toStringList();
    if (!ifaces.contains(DeviceIface) || !m_devices.remove(path))
        return;
    Q_EMIT devicesChanged();
    recompute();
}

void BluetoothMonitor::clearAll()
{
    if (!m_devices.isEmpty()) {
        m_devices.clear();
        Q_EMIT devicesChanged();
    }
    recompute();
}

void BluetoothMonitor::recompute()
{
    bool any = false;
    for (const BtDevice &d : qAsConst(m_devices)) {
        if (d.connected && m_watched.contains(d.address)) {
            any = true;
            break;
        }
    }
    if (any == m_anyWatchedConnected)
        return;
    m_anyWatchedConnected = any;
    Q_EMIT anyWatchedConnectedChanged(any);
}

QList<BtDevice> BluetoothMonitor::devices() const
{
    QList<BtDevice> list = m_devices.values();
    std::sort(list.begin(), list.end(), [](const BtDevice &a, const BtDevice &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return list;
}

QStringList BluetoothMonitor::connectedWatchedNames() const
{
    QStringList names;
    for (const BtDevice &d : qAsConst(m_devices))
        if (d.connected && m_watched.contains(d.address))
            names << d.name;
    names.sort(Qt::CaseInsensitive);
    return names;
}
