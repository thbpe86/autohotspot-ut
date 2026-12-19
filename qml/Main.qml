import QtQuick 2.12
import Lomiri.Components 1.3

MainView {
    id: root
    objectName: "mainView"
    applicationName: "autohotspot.thbpe86"
    automaticOrientation: true

    width: units.gu(45)
    height: units.gu(75)

    Page {
        anchors.fill: parent

        header: PageHeader {
            id: header
            title: i18n.tr("Auto Hotspot")
        }

        Flickable {
            anchors {
                top: header.bottom
                left: parent.left
                right: parent.right
                bottom: parent.bottom
            }
            contentHeight: column.height
            clip: true

            Column {
                id: column
                width: parent.width

                // --- master switch ---
                ListItem {
                    height: serviceLayout.height + (divider.visible ? divider.height : 0)
                    ListItemLayout {
                        id: serviceLayout
                        title.text: i18n.tr("Automatic hotspot")
                        subtitle.text: backend.serviceActive
                                       ? i18n.tr("Running in the background")
                                       : (backend.serviceEnabled ? i18n.tr("Enabled, but not running")
                                                                 : i18n.tr("Off"))
                        Switch {
                            SlotsLayout.position: SlotsLayout.Trailing
                            checked: backend.serviceEnabled
                            onClicked: {
                                backend.setServiceEnabled(!backend.serviceEnabled)
                                Qt.callLater(function() { checked = Qt.binding(function() { return backend.serviceEnabled }) })
                            }
                        }
                    }
                }

                // --- status ---
                ListItem {
                    height: statusLayout.height + (divider.visible ? divider.height : 0)
                    ListItemLayout {
                        id: statusLayout
                        title.text: i18n.tr("Hotspot")
                        subtitle.text: !backend.hotspotKnown ? i18n.tr("State unknown (indicator-network not running?)")
                                       : backend.hotspotEnabled ? i18n.tr("On") : i18n.tr("Off")
                        summary.text: backend.hotspotStored ? ""
                                      : i18n.tr("No hotspot set up yet. Set a name and password once in System Settings › Hotspot.")
                        summary.maximumLineCount: 3
                        Icon {
                            SlotsLayout.position: SlotsLayout.Leading
                            width: units.gu(3)
                            name: "network-wifi-symbolic"
                            color: backend.hotspotEnabled ? theme.palette.normal.positive
                                                          : theme.palette.normal.backgroundTertiaryText
                        }
                    }
                }

                Item {
                    visible: backend.lastError !== ""
                    width: parent.width
                    height: errorLabel.height + units.gu(2)
                    Label {
                        id: errorLabel
                        anchors.centerIn: parent
                        width: parent.width - units.gu(4)
                        text: backend.lastError
                        color: theme.palette.normal.negative
                        wrapMode: Text.WordWrap
                    }
                }

                // --- off delay ---
                ListItem {
                    height: delayLayout.height + (divider.visible ? divider.height : 0)
                    ListItemLayout {
                        id: delayLayout
                        title.text: i18n.tr("Switch off after (seconds)")
                        subtitle.text: i18n.tr("Once none of the devices has been connected for this long")
                        subtitle.maximumLineCount: 2
                        TextField {
                            SlotsLayout.position: SlotsLayout.Trailing
                            width: units.gu(9)
                            text: backend.offDelaySeconds
                            inputMethodHints: Qt.ImhDigitsOnly
                            validator: IntValidator { bottom: 5; top: 86400 }
                            function commit() {
                                if (acceptableInput)
                                    backend.offDelaySeconds = parseInt(text)
                            }
                            onAccepted: commit()
                            onActiveFocusChanged: if (!activeFocus) commit()
                        }
                    }
                }

                ListItem {
                    height: onlyOursLayout.height + (divider.visible ? divider.height : 0)
                    ListItemLayout {
                        id: onlyOursLayout
                        title.text: i18n.tr("Leave a hotspot I turned on myself")
                        subtitle.text: i18n.tr("Only switch off a hotspot this app turned on")
                        subtitle.maximumLineCount: 2
                        Switch {
                            SlotsLayout.position: SlotsLayout.Trailing
                            checked: backend.onlyDisableIfEnabledByUs
                            onClicked: {
                                backend.onlyDisableIfEnabledByUs = !backend.onlyDisableIfEnabledByUs
                                Qt.callLater(function() { checked = Qt.binding(function() { return backend.onlyDisableIfEnabledByUs }) })
                            }
                        }
                    }
                }

                // --- devices ---
                ListItem {
                    height: units.gu(5)
                    divider.visible: false
                    Label {
                        anchors {
                            left: parent.left
                            leftMargin: units.gu(2)
                            bottom: parent.bottom
                            bottomMargin: units.gu(1)
                        }
                        text: i18n.tr("Trigger devices")
                        font.bold: true
                    }
                }

                Label {
                    visible: deviceRepeater.count === 0
                    text: i18n.tr("No paired Bluetooth devices found. Pair a device in System Settings › Bluetooth first, and make sure Bluetooth is on.")
                    wrapMode: Text.WordWrap
                    width: parent.width - units.gu(4)
                    x: units.gu(2)
                }

                Repeater {
                    id: deviceRepeater
                    model: backend.devices
                    delegate: ListItem {
                        height: devLayout.height + (divider.visible ? divider.height : 0)
                        onClicked: backend.setWatched(modelData.address, !modelData.watched)
                        ListItemLayout {
                            id: devLayout
                            title.text: modelData.name
                            subtitle.text: modelData.address
                                           + (modelData.connected ? " · " + i18n.tr("connected") : "")
                            CheckBox {
                                SlotsLayout.position: SlotsLayout.Leading
                                checked: modelData.watched
                                onClicked: backend.setWatched(modelData.address, !modelData.watched)
                            }
                        }
                    }
                }
            }
        }
    }
}
