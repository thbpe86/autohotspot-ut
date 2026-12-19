#include "Backend.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace {
const QString UnitName = QStringLiteral("autohotspot.service");

QString unitPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/systemd/user/") + UnitName;
}

// Prefer the "current" symlink so the unit keeps working after app updates.
QString daemonPath()
{
    const QString stable = QStringLiteral("/opt/click.ubuntu.com/" APP_ID "/current/autohotspotd");
    if (QFileInfo::exists(stable))
        return stable;
    return QCoreApplication::applicationDirPath() + QStringLiteral("/autohotspotd");
}
}

Backend::Backend(QObject *parent)
    : QObject(parent)
    , m_config(Config::load())
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(800);
    connect(&m_saveTimer, &QTimer::timeout, this, &Backend::saveNow);

    m_pollTimer.setInterval(4000);
    connect(&m_pollTimer, &QTimer::timeout, this, &Backend::refreshService);
    m_pollTimer.start();

    connect(&m_bt, &BluetoothMonitor::devicesChanged, this, &Backend::devicesChanged);
    m_bt.setWatched(m_config.devices);
    m_bt.start();

    connect(&m_hotspot, &HotspotController::stateChanged, this, &Backend::hotspotChanged);
    connect(&m_hotspot, &HotspotController::stateUnknown, this, &Backend::hotspotChanged);
    connect(&m_hotspot, &HotspotController::storedChanged, this, &Backend::hotspotChanged);
    m_hotspot.start();

    refreshService();
}

QVariantList Backend::devices() const
{
    QVariantList list;
    const QList<BtDevice> devs = m_bt.devices();
    for (const BtDevice &d : devs) {
        const bool watched = m_config.devices.contains(d.address);
        if (!d.paired && !watched)
            continue; // only paired devices are useful here
        QVariantMap m;
        m.insert(QStringLiteral("name"), d.name);
        m.insert(QStringLiteral("address"), d.address);
        m.insert(QStringLiteral("connected"), d.connected);
        m.insert(QStringLiteral("watched"), watched);
        list << m;
    }
    return list;
}

void Backend::setWatched(const QString &address, bool watched)
{
    const QString mac = Config::normalizeMac(address);
    if (watched == m_config.devices.contains(mac))
        return;
    if (watched)
        m_config.devices << mac;
    else
        m_config.devices.removeAll(mac);
    m_bt.setWatched(m_config.devices);
    Q_EMIT devicesChanged();
    scheduleSave();
}

void Backend::setOffDelaySeconds(int s)
{
    s = qBound(5, s, 24 * 3600);
    if (s == m_config.offDelaySeconds)
        return;
    m_config.offDelaySeconds = s;
    Q_EMIT configChanged();
    scheduleSave();
}

void Backend::setOnlyDisableIfEnabledByUs(bool v)
{
    if (v == m_config.onlyDisableIfEnabledByUs)
        return;
    m_config.onlyDisableIfEnabledByUs = v;
    Q_EMIT configChanged();
    scheduleSave();
}

void Backend::scheduleSave()
{
    m_saveTimer.start();
}

void Backend::saveNow()
{
    if (!m_config.save()) {
        setError(tr("Could not save settings to %1").arg(Config::filePath()));
        return;
    }
    // The daemon reads its config at start, so restart it to pick up changes.
    if (m_serviceActive)
        systemctl({QStringLiteral("restart"), UnitName});
    refreshService();
}

bool Backend::installUnit()
{
    const QString templatePath = QCoreApplication::applicationDirPath()
                                 + QStringLiteral("/autohotspot.service.in");
    QFile tmpl(templatePath);
    if (!tmpl.open(QIODevice::ReadOnly)) {
        setError(tr("Missing %1").arg(templatePath));
        return false;
    }
    QString unit = QString::fromUtf8(tmpl.readAll());
    unit.replace(QStringLiteral("@DAEMON_PATH@"), daemonPath());

    const QString path = unitPath();
    QFile existing(path);
    if (existing.open(QIODevice::ReadOnly) && QString::fromUtf8(existing.readAll()) == unit)
        return true;
    existing.close();

    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(tr("Could not write %1").arg(path));
        return false;
    }
    out.write(unit.toUtf8());
    out.close();
    return systemctl({QStringLiteral("daemon-reload")});
}

void Backend::setServiceEnabled(bool enabled)
{
    setError(QString());
    if (enabled) {
        if (m_saveTimer.isActive()) {
            m_saveTimer.stop();
            m_config.save();
        }
        if (installUnit())
            systemctl({QStringLiteral("enable"), QStringLiteral("--now"), UnitName});
    } else {
        systemctl({QStringLiteral("disable"), QStringLiteral("--now"), UnitName});
    }
    refreshService();
}

void Backend::refreshService()
{
    QString active, enabled;
    systemctl({QStringLiteral("is-active"), UnitName}, &active);
    systemctl({QStringLiteral("is-enabled"), UnitName}, &enabled);
    const bool a = active.trimmed() == QLatin1String("active");
    const bool e = enabled.trimmed() == QLatin1String("enabled");
    if (a != m_serviceActive || e != m_serviceEnabled) {
        m_serviceActive = a;
        m_serviceEnabled = e;
        Q_EMIT serviceChanged();
    }
}

bool Backend::systemctl(const QStringList &args, QString *out)
{
    QProcess p;
    p.start(QStringLiteral("systemctl"), QStringList{QStringLiteral("--user")} + args);
    if (!p.waitForFinished(15000)) {
        setError(tr("systemctl %1 timed out").arg(args.join(' ')));
        p.kill();
        return false;
    }
    if (out) {
        *out = QString::fromUtf8(p.readAllStandardOutput());
        return true; // is-active / is-enabled use exit codes for state, not errors
    }
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
        setError(tr("systemctl %1 failed: %2")
                     .arg(args.join(' '), QString::fromUtf8(p.readAllStandardError()).trimmed()));
        return false;
    }
    return true;
}

void Backend::setError(const QString &e)
{
    if (e == m_lastError)
        return;
    if (!e.isEmpty())
        qWarning().noquote() << e;
    m_lastError = e;
    Q_EMIT lastErrorChanged();
}
