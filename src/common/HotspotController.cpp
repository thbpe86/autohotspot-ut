#include "HotspotController.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDebug>

namespace {
const QString Service = QStringLiteral("com.lomiri.connectivity1");
const QString StatusPath = QStringLiteral("/com/lomiri/connectivity1/NetworkingStatus");
const QString StatusIface = QStringLiteral("com.lomiri.connectivity1.NetworkingStatus");
const QString PrivatePath = QStringLiteral("/com/lomiri/connectivity1/Private");
const QString PrivateIface = QStringLiteral("com.lomiri.connectivity1.Private");
const QString PropsIface = QStringLiteral("org.freedesktop.DBus.Properties");
}

HotspotController::HotspotController(QObject *parent)
    : QObject(parent)
{
}

void HotspotController::start()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning() << "Cannot connect to the session bus:" << bus.lastError().message();
        return;
    }

    bus.connect(Service, StatusPath, PropsIface, QStringLiteral("PropertiesChanged"), this,
                SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
    bus.connect(Service, PrivatePath, PrivateIface, QStringLiteral("ReportError"), this,
                SLOT(onReportError(int)));

    m_watcher = new QDBusServiceWatcher(Service, bus,
                                        QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(m_watcher, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        qInfo() << "indicator-network appeared, reading hotspot state";
        refresh();
    });
    connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        qInfo() << "indicator-network went away, hotspot state unknown";
        m_known = false;
        Q_EMIT stateUnknown();
    });

    if (bus.interface()->isServiceRegistered(Service))
        refresh();
    else
        qInfo().noquote() << "Waiting for indicator-network (" + Service + ")";
}

void HotspotController::refresh()
{
    QDBusMessage msg = QDBusMessage::createMethodCall(Service, StatusPath, PropsIface,
                                                      QStringLiteral("GetAll"));
    msg << StatusIface;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        QDBusPendingReply<QVariantMap> reply = *call;
        if (reply.isError()) {
            qWarning() << "Reading hotspot state failed:" << reply.error().message();
            return;
        }
        applyProps(reply.value());
    });
}

void HotspotController::applyProps(const QVariantMap &props)
{
    if (props.contains(QStringLiteral("HotspotStored"))) {
        const bool stored = props.value(QStringLiteral("HotspotStored")).toBool();
        if (stored != m_stored) {
            m_stored = stored;
            Q_EMIT storedChanged(stored);
        }
        if (!stored)
            qWarning() << "No hotspot is set up yet: open System Settings > Hotspot once"
                          " and set a name and password";
    }
    if (props.contains(QStringLiteral("HotspotEnabled"))) {
        const bool en = props.value(QStringLiteral("HotspotEnabled")).toBool();
        const bool wasKnown = m_known;
        m_known = true;
        if (!wasKnown || en != m_enabled) {
            m_enabled = en;
            qInfo() << "Hotspot is" << (en ? "on" : "off");
            Q_EMIT stateChanged(en);
        }
    }
}

void HotspotController::onPropertiesChanged(const QString &iface, const QVariantMap &changed,
                                            const QStringList &invalidated)
{
    if (iface != StatusIface)
        return;
    if (invalidated.contains(QStringLiteral("HotspotEnabled"))
        || invalidated.contains(QStringLiteral("HotspotStored"))) {
        refresh();
    }
    applyProps(changed);
}

void HotspotController::onReportError(int reason)
{
    const QString text = QStringLiteral("indicator-network reported error %1").arg(reason);
    qWarning().noquote() << text;
    Q_EMIT error(text);
}

void HotspotController::setEnabled(bool enabled)
{
    if (enabled && !m_stored) {
        const QString text = QStringLiteral(
            "Cannot enable the hotspot: set it up once in System Settings > Hotspot");
        qWarning().noquote() << text;
        Q_EMIT error(text);
        // Still try: some builds report HotspotStored late.
    }
    QDBusMessage msg = QDBusMessage::createMethodCall(Service, PrivatePath, PrivateIface,
                                                      QStringLiteral("SetHotspotEnabled"));
    msg << enabled;
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
    connect(w, &QDBusPendingCallWatcher::finished, this,
            [this, enabled](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        QDBusPendingReply<> reply = *call;
        if (reply.isError()) {
            const QString text = QStringLiteral("SetHotspotEnabled(%1) failed: %2")
                                     .arg(enabled ? "true" : "false", reply.error().message());
            qWarning().noquote() << text;
            Q_EMIT error(text);
            refresh(); // resync our view with reality
        }
    });
}
