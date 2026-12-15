import QtQuick
import QtQuick.Layouts
import FeatherOS.Store
import FeatherOS.UI as UI

// Shown when the Flathub catalogue is not cached or offline so users get an
// immediate path to connect Wi-Fi and refresh instead of an empty state.
Rectangle {
    id: banner

    visible: Catalog.ready && !Catalog.flathubAvailable
    implicitHeight: visible ? row.implicitHeight + 28 : 0
    radius: Metrics.radiusCard
    color: Metrics.card
    border.width: 1
    border.color: Metrics.divider

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: 14
        spacing: 14

        StoreIcon {
            name: "reach-globe"
            size: 20
            color: UI.Style.accent
            Layout.alignment: Qt.AlignVCenter
        }

        Column {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 2

            UI.Label {
                width: parent.width
                text: qsTr("Connect to the internet to load all Flathub and FeatherOS apps.")
                size: 13.5
                font.weight: UI.Style.weightSemiBold
                wrapMode: Text.Wrap
            }

            UI.Label {
                width: parent.width
                text: Catalog.checking ? qsTr("Refreshing the app catalogue…")
                    : qsTr("Your built-in apps still show below. Connect to Wi-Fi and retry to browse thousands more.")
                size: 12.5
                color: Metrics.inkSecondary
                wrapMode: Text.Wrap
            }
        }

        PillButton {
            text: qsTr("Wi-Fi settings")
            onClicked: Catalog.openSettings("network")
        }

        PillButton {
            filled: true
            enabled: !Catalog.checking
            text: Catalog.checking ? qsTr("Retrying…") : qsTr("Retry")
            onClicked: Catalog.refresh()
        }
    }
}
