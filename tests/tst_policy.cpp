#include "HotspotPolicy.h"

#include <QSignalSpy>
#include <QtTest>

// Uses a 100 ms off-delay in place of 60 s.
static const int Delay = 100;

class TstPolicy : public QObject
{
    Q_OBJECT

private:
    // Simulates indicator-network: every request immediately becomes the new state.
    static void autoApply(HotspotPolicy &p)
    {
        QObject::connect(&p, &HotspotPolicy::requestHotspot, &p,
                         [&p](bool on) { p.onHotspotStateChanged(on); });
    }

private Q_SLOTS:
    void connectTurnsHotspotOn()
    {
        HotspotPolicy p(Delay, true);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true);
        QCOMPARE(req.count(), 1);
        QCOMPARE(req.at(0).at(0).toBool(), true);
        QVERIFY(p.enabledByUs());
    }

    void connectWhileAlreadyOnDoesNothing()
    {
        HotspotPolicy p(Delay, true);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(true);
        p.onWatchedConnectedChanged(true);
        QCOMPARE(req.count(), 0);
        QVERIFY(!p.enabledByUs());
    }

    void reconnectWithinDelayKeepsItOn()
    {
        HotspotPolicy p(Delay, true);
        autoApply(p);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true);
        p.onWatchedConnectedChanged(false);
        QVERIFY(p.offTimerActive());
        QTest::qWait(Delay / 2);
        p.onWatchedConnectedChanged(true);
        QVERIFY(!p.offTimerActive());
        QTest::qWait(Delay * 2);
        QCOMPARE(req.count(), 1); // only the initial "on"
    }

    void disconnectLongerThanDelayTurnsItOff()
    {
        HotspotPolicy p(Delay, true);
        autoApply(p);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true);
        p.onWatchedConnectedChanged(false);
        QTest::qWait(Delay / 2);
        QCOMPARE(req.count(), 1); // still on before the delay
        QTRY_COMPARE_WITH_TIMEOUT(req.count(), 2, Delay * 5);
        QCOMPARE(req.at(1).at(0).toBool(), false);
        QVERIFY(!p.enabledByUs());
    }

    void manualHotspotIsNeverTurnedOff()
    {
        HotspotPolicy p(Delay, true);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(true); // user turned it on by hand
        p.onWatchedConnectedChanged(true);
        p.onWatchedConnectedChanged(false);
        QTest::qWait(Delay * 3);
        QCOMPARE(req.count(), 0);
    }

    void manualOffThenOnIsNotOurs()
    {
        HotspotPolicy p(Delay, true);
        autoApply(p);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true); // we turn it on
        p.onHotspotStateChanged(false);    // user turns it off
        p.onHotspotStateChanged(true);     // user turns it on again
        p.onWatchedConnectedChanged(false);
        QTest::qWait(Delay * 3);
        QCOMPARE(req.count(), 1);
    }

    void turnsOffManualHotspotWhenConfigured()
    {
        HotspotPolicy p(Delay, false);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(true);
        p.onWatchedConnectedChanged(true);
        p.onWatchedConnectedChanged(false);
        QTRY_COMPARE_WITH_TIMEOUT(req.count(), 1, Delay * 5);
        QCOMPARE(req.at(0).at(0).toBool(), false);
    }

    // The monitor reports "any watched device connected", so several devices
    // only produce false after the last one has gone. This checks the policy
    // ignores repeated "true" while a second device joins.
    void severalDevicesOffOnlyAfterLast()
    {
        HotspotPolicy p(Delay, true);
        autoApply(p);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true);
        p.onWatchedConnectedChanged(true); // second device: no change
        QTest::qWait(Delay * 2);
        QCOMPARE(req.count(), 1);
        p.onWatchedConnectedChanged(false); // last one gone
        QTRY_COMPARE_WITH_TIMEOUT(req.count(), 2, Delay * 5);
    }

    void connectBeforeHotspotStateKnown()
    {
        HotspotPolicy p(Delay, true);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onWatchedConnectedChanged(true); // indicator-network not up yet
        QCOMPARE(req.count(), 0);
        p.onHotspotStateChanged(false);
        QCOMPARE(req.count(), 1);
        QCOMPARE(req.at(0).at(0).toBool(), true);
    }

    void restartWithOurHotspotOnStartsTimer()
    {
        HotspotPolicy p(Delay, true);
        p.setEnabledByUs(true); // restored from the state file
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(true);
        QVERIFY(p.offTimerActive());
        QTRY_COMPARE_WITH_TIMEOUT(req.count(), 1, Delay * 5);
        QCOMPARE(req.at(0).at(0).toBool(), false);
    }

    void retriesWhenHotspotDoesNotComeOn()
    {
        HotspotPolicy p(Delay, true);
        p.setRetry(50, 3);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true);
        QTRY_COMPARE_WITH_TIMEOUT(req.count(), 3, 1000);
        QTest::qWait(200);
        QCOMPARE(req.count(), 3); // gives up after 3 attempts
        QVERIFY(!p.enabledByUs());
    }

    void retryStopsOnceItComesOn()
    {
        // Retry interval well above QTRY's 50 ms polling, so the test reacts
        // between attempt 2 and 3 even on a slow phone.
        HotspotPolicy p(Delay, true);
        p.setRetry(300, 3);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true);
        QTRY_COMPARE_WITH_TIMEOUT(req.count(), 2, 2000);
        p.onHotspotStateChanged(true); // second attempt worked
        QTest::qWait(700);
        QCOMPARE(req.count(), 2);
        QVERIFY(p.enabledByUs());
    }

    void noRetryAfterUserSwitchesItOff()
    {
        HotspotPolicy p(Delay, true);
        p.setRetry(50, 3);
        autoApply(p);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true); // on
        p.onHotspotStateChanged(false);    // user switches it off
        QTest::qWait(200);
        QCOMPARE(req.count(), 1);
        QVERIFY(!p.enabledByUs());
    }

    void noRetryAfterDeviceLeaves()
    {
        HotspotPolicy p(Delay, true);
        p.setRetry(50, 3);
        QSignalSpy req(&p, &HotspotPolicy::requestHotspot);
        p.onHotspotStateChanged(false);
        p.onWatchedConnectedChanged(true);
        p.onWatchedConnectedChanged(false);
        QTest::qWait(300);
        QCOMPARE(req.count(), 1);
        QVERIFY(!p.enabledByUs()); // cleared when the off-timer found it off
    }
};

QTEST_GUILESS_MAIN(TstPolicy)
#include "tst_policy.moc"
