#include "Config.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>

namespace {
const char *const KeyDevices = "devices";
const char *const KeyOffDelay = "offDelaySeconds";
const char *const KeyOnlyOurs = "onlyDisableIfEnabledByUs";
}

QString Config::configDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/" APP_ID);
}

QString Config::filePath()
{
    return configDir() + QStringLiteral("/autohotspot.conf");
}

QString Config::stateFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation)
           + QStringLiteral("/" APP_ID "/state.conf");
}

QString Config::normalizeMac(const QString &mac)
{
    return mac.trimmed().toUpper();
}

Config Config::load()
{
    Config c;
    QSettings s(filePath(), QSettings::IniFormat);
    const QStringList devs = s.value(KeyDevices).toStringList();
    for (const QString &d : devs) {
        const QString mac = normalizeMac(d);
        if (!mac.isEmpty() && !c.devices.contains(mac))
            c.devices << mac;
    }
    c.offDelaySeconds = qBound(5, s.value(KeyOffDelay, 60).toInt(), 24 * 3600);
    c.onlyDisableIfEnabledByUs = s.value(KeyOnlyOurs, true).toBool();
    return c;
}

bool Config::save() const
{
    QDir().mkpath(configDir());
    QSettings s(filePath(), QSettings::IniFormat);
    s.setValue(KeyDevices, devices);
    s.setValue(KeyOffDelay, offDelaySeconds);
    s.setValue(KeyOnlyOurs, onlyDisableIfEnabledByUs);
    s.sync();
    return s.status() == QSettings::NoError;
}
