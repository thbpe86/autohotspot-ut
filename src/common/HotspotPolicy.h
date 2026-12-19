#pragma once

#include <QObject>
#include <QTimer>

// Pure decision logic, no D-Bus. Inputs: "is any watched device connected"
// and "is the hotspot on" (or unknown). Output: requestHotspot(bool).
//
// Rules:
//  * A watched device connects  -> cancel the off-timer; if the hotspot is
//    off, ask for it on and remember that we turned it on (enabledByUs).
//  * The last watched device disconnects -> start the off-timer.
//  * The off-timer fires and still nothing is connected -> ask for the
//    hotspot off, but (by default) only if we were the ones who turned it on.
//  * The hotspot goes off for any reason -> forget enabledByUs, so a hotspot
//    the user later turns on by hand is never switched off by us.
class HotspotPolicy : public QObject
{
    Q_OBJECT
public:
    explicit HotspotPolicy(int offDelayMs, bool onlyDisableIfEnabledByUs,
                           QObject *parent = nullptr);

    // If the hotspot has not come on retryMs after we asked, ask again (the
    // Wi-Fi driver can refuse to start the AP for a few seconds at a time).
    void setRetry(int retryMs, int maxAttempts);

    // Restores state saved by a previous daemon run (call before any input).
    void setEnabledByUs(bool v);
    bool enabledByUs() const { return m_enabledByUs; }
    bool offTimerActive() const { return m_offTimer.isActive(); }

public Q_SLOTS:
    void onWatchedConnectedChanged(bool anyConnected);
    void onHotspotStateChanged(bool enabled);
    void onHotspotStateUnknown();

Q_SIGNALS:
    void requestHotspot(bool enabled);
    void enabledByUsChanged(bool enabledByUs);

private:
    void tryEnable();
    void onOffTimeout();
    void updateEnabledByUs(bool v);
    void requestOn();
    void onRetryTimeout();

    QTimer m_offTimer;
    QTimer m_retryTimer;
    int m_maxAttempts = 3;
    int m_attempts = 0;
    bool m_awaitingOn = false;   // asked for "on", not seen it come on yet
    bool m_onlyOurs;
    bool m_anyConnected = false;
    bool m_hotspotKnown = false;
    bool m_hotspotOn = false;
    bool m_enabledByUs = false;
    bool m_enablePending = false; // wanted "on" while the hotspot state was unknown
};
