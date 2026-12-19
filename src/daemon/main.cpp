// autohotspotd: runs as a systemd user service, turns the hotspot on when a
// watched Bluetooth device connects and off when none has been connected for
// offDelaySeconds.

#include "BluetoothMonitor.h"
#include "Config.h"
#include "HotspotController.h"
#include "HotspotPolicy.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <csignal>

static void quitOnSignal(int)
{
    QCoreApplication::quit();
}

int main(int argc, char *argv[])
{
    qSetMessagePattern(QStringLiteral("%{if-warning}warning: %{endif}%{if-critical}error: %{endif}%{message}"));
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("autohotspotd"));

    std::signal(SIGTERM, quitOnSignal);
    std::signal(SIGINT, quitOnSignal);

    const Config cfg = Config::load();
    qInfo().noquote() << "Config:" << Config::filePath();
    qInfo().noquote() << "Watching devices:"
                      << (cfg.devices.isEmpty() ? QStringLiteral("(none)") : cfg.devices.join(", "));
    qInfo() << "Switch-off delay:" << cfg.offDelaySeconds << "s;"
            << "only switch off a hotspot we turned on:" << cfg.onlyDisableIfEnabledByUs;

    // Remember across restarts whether we turned the current hotspot on, so a
    // restart (for example after changing settings) does not leave it on forever.
    QDir().mkpath(QFileInfo(Config::stateFilePath()).absolutePath());
    QSettings state(Config::stateFilePath(), QSettings::IniFormat);

    HotspotPolicy policy(cfg.offDelaySeconds * 1000, cfg.onlyDisableIfEnabledByUs);
    policy.setEnabledByUs(state.value(QStringLiteral("enabledByUs"), false).toBool());

    HotspotController hotspot;
    BluetoothMonitor bt;
    bt.setWatched(cfg.devices);

    QObject::connect(&policy, &HotspotPolicy::enabledByUsChanged, [&state](bool v) {
        state.setValue(QStringLiteral("enabledByUs"), v);
        state.sync();
    });
    QObject::connect(&policy, &HotspotPolicy::requestHotspot, &hotspot, &HotspotController::setEnabled);
    QObject::connect(&hotspot, &HotspotController::stateChanged, &policy, &HotspotPolicy::onHotspotStateChanged);
    QObject::connect(&hotspot, &HotspotController::stateUnknown, &policy, &HotspotPolicy::onHotspotStateUnknown);
    QObject::connect(&bt, &BluetoothMonitor::anyWatchedConnectedChanged, &policy,
                     [&policy, &bt](bool any) {
        if (any)
            qInfo().noquote() << "Watched device connected:" << bt.connectedWatchedNames().join(", ");
        policy.onWatchedConnectedChanged(any);
    });

    hotspot.start();
    bt.start();

    const int rc = app.exec();
    qInfo() << "Stopping";
    return rc;
}
