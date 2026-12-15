import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 1: Welcome screen.
StepPage {
    id: page

    signal next()

    gap: 20
    title: qsTr("Welcome to FeatherOS")
    subtitle: qsTr("Let's get your computer ready in a few quick steps. Everything stays private and local on your device.")
    note: qsTr("Takes about 3 minutes. You can change any setting later in Settings.")
    Component.onCompleted: focusQuietly(startButton)

    UI.Card {
        Layout.fillWidth: true
        tinted: true

        Item {
            width: parent.width
            implicitHeight: Math.max(82, heroRow.implicitHeight + 28)

            RowLayout {
                id: heroRow
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 16

                Logo {
                    width: 44
                    height: 44
                    Layout.alignment: Qt.AlignVCenter
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    UI.Label {
                        Layout.fillWidth: true
                        text: qsTr("Built for speed, privacy, and local AI")
                        size: 15
                        font.weight: UI.Style.weightSemiBold
                    }

                    UI.Label {
                        Layout.fillWidth: true
                        text: qsTr("No cloud sign-in required. Your files, apps, and local AI assistant run right on this computer.")
                        size: 13
                        color: UI.Style.inkMuted
                        wrapMode: Text.WordWrap
                        elide: Text.ElideNone
                    }
                }
            }
        }
    }

    UI.Card {
        Layout.fillWidth: true

        Column {
            width: parent.width

            UI.ListRow {
                iconName: "shield-check"
                title: qsTr("Private by default")
                description: qsTr("No telemetry, no advertising ID, and local-only search from Start.")
            }

            UI.ListRow {
                iconName: "chip"
                title: qsTr("On-device AI ready offline")
                description: qsTr("Built-in local language and vision models work without sending data to the cloud.")
            }

            UI.ListRow {
                iconName: "desktop"
                title: qsTr("Familiar desktop experience")
                description: qsTr("Choose your language, keyboard, security, and desktop layout before launching.")
            }
        }
    }

    buttons: [
        UI.Button {
            id: startButton
            text: qsTr("Get started")
            kind: "primary"
            onClicked: page.next()
        }
    ]
}
