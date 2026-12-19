#pragma once

#include <QObject>
#include <QVariantMap>

class QDBusServiceWatcher;

// Reads and switches the Wi-Fi hotspot through lomiri-indicator-network on the
// session bus (the same API System Settings uses):
//   state:  com.lomiri.connectivity1.NetworkingStatus  HotspotEnabled / HotspotStored
//   switch: com.lomiri.connectivity1.Private           SetHotspotEnabled(b)
class HotspotController : public QObject
{
    Q_OBJECT
public:
    explicit HotspotController(QObject *parent = nullptr);

    void start();
    void setEnabled(bool enabled);

    bool available() const { return m_known; }
    bool enabled() const { return m_enabled; }
    bool stored() const { return m_stored; } // false = hotspot never set up in System Settings

Q_SIGNALS:
    void stateChanged(bool enabled);
    void stateUnknown();
    void storedChanged(bool stored);
    void error(const QString &message);

private Q_SLOTS:
    void onPropertiesChanged(const QString &iface, const QVariantMap &changed,
                             const QStringList &invalidated);
    void onReportError(int reason);

private:
    void refresh();
    void applyProps(const QVariantMap &props);

    QDBusServiceWatcher *m_watcher = nullptr;
    bool m_known = false;
    bool m_enabled = false;
    bool m_stored = true;
};
