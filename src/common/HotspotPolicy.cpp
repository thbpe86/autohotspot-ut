#include "HotspotPolicy.h"

#include <QDebug>

HotspotPolicy::HotspotPolicy(int offDelayMs, bool onlyDisableIfEnabledByUs, QObject *parent)
    : QObject(parent)
    , m_onlyOurs(onlyDisableIfEnabledByUs)
{
    m_offTimer.setSingleShot(true);
    m_offTimer.setInterval(offDelayMs);
    connect(&m_offTimer, &QTimer::timeout, this, &HotspotPolicy::onOffTimeout);

    m_retryTimer.setSingleShot(true);
    m_retryTimer.setInterval(20000);
    connect(&m_retryTimer, &QTimer::timeout, this, &HotspotPolicy::onRetryTimeout);
}

void HotspotPolicy::setRetry(int retryMs, int maxAttempts)
{
    m_retryTimer.setInterval(retryMs);
    m_maxAttempts = qMax(1, maxAttempts);
}

void HotspotPolicy::setEnabledByUs(bool v)
{
    m_enabledByUs = v;
}

void HotspotPolicy::updateEnabledByUs(bool v)
{
    if (m_enabledByUs == v)
        return;
    m_enabledByUs = v;
    Q_EMIT enabledByUsChanged(v);
}

void HotspotPolicy::onWatchedConnectedChanged(bool anyConnected)
{
    if (anyConnected == m_anyConnected)
        return;
    m_anyConnected = anyConnected;

    if (anyConnected) {
        if (m_offTimer.isActive())
            qInfo() << "Watched device back, cancelling switch-off timer";
        m_offTimer.stop();
        tryEnable();
    } else {
        m_enablePending = false;
        m_awaitingOn = false;
        m_retryTimer.stop();
        qInfo() << "No watched device connected, hotspot goes off in"
                << m_offTimer.interval() / 1000.0 << "s unless one reconnects";
        m_offTimer.start();
    }
}

void HotspotPolicy::tryEnable()
{
    if (!m_hotspotKnown) {
        qInfo() << "Hotspot state not known yet, will enable once it is";
        m_enablePending = true;
        return;
    }
    m_enablePending = false;
    if (m_hotspotOn)
        return; // already on (maybe by hand): leave enabledByUs as it is
    m_attempts = 0;
    requestOn();
}

void HotspotPolicy::requestOn()
{
    ++m_attempts;
    qInfo() << "Turning hotspot on, attempt" << m_attempts << "of" << m_maxAttempts;
    updateEnabledByUs(true);
    m_awaitingOn = true;
    m_retryTimer.start();
    Q_EMIT requestHotspot(true);
}

void HotspotPolicy::onRetryTimeout()
{
    if (!m_awaitingOn || !m_anyConnected)
        return;
    if (m_hotspotKnown && m_hotspotOn) {
        m_awaitingOn = false;
        return;
    }
    if (m_attempts >= m_maxAttempts) {
        qWarning() << "Hotspot did not come on after" << m_attempts << "attempts, giving up"
                   << "until a watched device connects again";
        m_awaitingOn = false;
        updateEnabledByUs(false);
        return;
    }
    if (!m_hotspotKnown) {
        m_retryTimer.start(); // indicator-network restarting: wait for it
        return;
    }
    requestOn();
}

void HotspotPolicy::onHotspotStateChanged(bool enabled)
{
    const bool wasKnown = m_hotspotKnown;
    m_hotspotKnown = true;
    m_hotspotOn = enabled;

    if (enabled) {
        m_awaitingOn = false;
        m_retryTimer.stop();
    } else if (!m_awaitingOn) {
        // Off while we were not waiting for it to come on: treat it as
        // final (user switched it off, or we did).
        updateEnabledByUs(false);
    }

    if (!wasKnown) {
        if (m_anyConnected && m_enablePending) {
            tryEnable();
        } else if (enabled && m_enabledByUs && !m_anyConnected && !m_offTimer.isActive()) {
            // Daemon restarted while a hotspot we enabled was on and no device
            // is connected: give devices the normal grace period.
            qInfo() << "Hotspot we turned on is still on and no watched device is connected,"
                    << "it goes off in" << m_offTimer.interval() / 1000.0 << "s unless one connects";
            m_offTimer.start();
        }
    }
}

void HotspotPolicy::onHotspotStateUnknown()
{
    m_hotspotKnown = false;
    if (m_anyConnected)
        m_enablePending = true;
}

void HotspotPolicy::onOffTimeout()
{
    if (m_anyConnected)
        return;
    if (!m_hotspotKnown)
        return;
    if (!m_hotspotOn) {
        updateEnabledByUs(false); // e.g. an "on" request that never succeeded
        return;
    }
    if (m_onlyOurs && !m_enabledByUs) {
        qInfo() << "Hotspot was turned on by hand, leaving it on";
        return;
    }
    qInfo() << "Turning hotspot off";
    updateEnabledByUs(false);
    Q_EMIT requestHotspot(false);
}
