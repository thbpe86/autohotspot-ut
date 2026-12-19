#pragma once

#include <QString>
#include <QStringList>

// Settings shared by the UI (writes them) and the daemon (reads them at start).
// Stored as an ini file in the app's own config folder, which an unconfined
// click app and a plain user service can both reach.
struct Config
{
    QStringList devices;            // watched Bluetooth MAC addresses, upper case
    int offDelaySeconds = 60;       // how long all devices must be gone before switching off
    bool onlyDisableIfEnabledByUs = true;

    static QString configDir();     // ~/.config/<APP_ID>
    static QString filePath();      // ~/.config/<APP_ID>/autohotspot.conf
    static QString stateFilePath(); // ~/.cache/<APP_ID>/state.conf (daemon runtime state)

    static Config load();
    bool save() const;

    static QString normalizeMac(const QString &mac);
};
