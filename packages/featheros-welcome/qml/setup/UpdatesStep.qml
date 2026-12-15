import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 11: System updates preference and readiness status.
StepPage {
    id: page

    signal next()
    signal back()

    gap: 18
    title: qsTr("System updates")
    subtitle: qsTr("Keep FeatherOS protected with security patches, kernel fixes, and app updates.")
    note: Privacy.error.length > 0 ? Privacy.error : qsTr("You can check for and install updates anytime in Discover or Settings > Windows Update.")
    noteColor: Privacy.error.length > 0 ? UI.Style.warning : UI.Style.inkMuted
    Component.onCompleted: focusQuietly(continueButton)

    UI.Card {
        Layout.fillWidth: true

        Column {
            width: parent.width

            UI.SettingRow {
                iconName: "update"
                title: qsTr("Check for security updates automatically")
                description: qsTr("Checks Debian and FeatherOS repositories daily. Nothing personal is sent.")

                UI.Toggle {
                    text: checked ? qsTr("On") : qsTr("Off")
                    checked: Privacy.updateChecks
                    locked: !Privacy.updateChecksAvailable || Privacy.busy
                    lockedReason: Privacy.busy ? qsTr("Saving your change") : qsTr("The update checker isn't installed on this computer.")
                    Accessible.name: qsTr("Check for security updates automatically")
                    onToggled: Privacy.setUpdateChecks(checked)
                }
            }

            UI.ListRow {
                iconName: FirstBoot.wifi.online ? "check" : "info"
                title: FirstBoot.wifi.online ? qsTr("Network connected") : qsTr("Currently offline")
                description: FirstBoot.wifi.online
                    ? qsTr("Security updates will run in the background right after your desktop opens so setup stays fast.")
                    : qsTr("You aren't connected to the internet right now. Updates will check automatically once you go online.")
                status: FirstBoot.wifi.online ? qsTr("Ready") : qsTr("Deferred")
            }
        }
    }

    buttons: [
        UI.Button {
            text: qsTr("Back")
            onClicked: page.back()
        },
        UI.Button {
            id: continueButton
            text: qsTr("Continue")
            kind: "primary"
            enabled: !Privacy.busy
            onClicked: page.next()
        }
    ]
}
