import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 13: Final summary and Desktop launch handoff.
StepPage {
    id: page

    signal back()
    signal launch()

    property string accountRealName: ""
    property string accountComputerName: FirstBoot.suggestedComputerName
    readonly property bool busyLaunch: FirstBoot.state === "finishing" || FirstBoot.state === "signing-in"

    function labelForValue(list, val) {
        const item = list.find(e => e.value === val);
        return item ? item.text : val;
    }

    gap: 18
    title: qsTr("Ready to launch FeatherOS")
    subtitle: qsTr("Everything is configured. Review your choices below and launch your desktop.")
    note: FirstBoot.state === "failed" ? FirstBoot.error
        : FirstBoot.state === "signing-in" ? qsTr("Signing in to your new desktop...")
        : FirstBoot.state === "finishing" ? qsTr("Saving preferences and preparing your workspace...")
        : qsTr("Press Launch FeatherOS to enter your desktop.")
    noteColor: FirstBoot.state === "failed" ? UI.Style.danger : UI.Style.inkMuted
    Component.onCompleted: focusQuietly(launchButton)

    UI.Card {
        Layout.fillWidth: true

        Column {
            width: parent.width

            UI.ListRow {
                iconName: "account"
                title: qsTr("User account")
                status: page.accountRealName.length > 0 ? page.accountRealName : FirstBoot.accountName
            }

            UI.ListRow {
                iconName: "computer"
                title: qsTr("Computer name")
                status: page.accountComputerName.length > 0 ? page.accountComputerName : FirstBoot.computerName
            }

            UI.ListRow {
                iconName: "language"
                title: qsTr("Language & keyboard")
                status: page.labelForValue(FirstBoot.languages, FirstBoot.language) + " · " + FirstBoot.keyboardLayout.toUpperCase()
            }

            UI.ListRow {
                iconName: "clock"
                title: qsTr("Time zone")
                status: FirstBoot.timeZone.replace(/_/g, " ")
            }

            UI.ListRow {
                iconName: "palette"
                title: qsTr("Appearance")
                status: Setup.automaticTheme ? qsTr("Automatic")
                    : Setup.colourScheme === "FeatherOSLight" ? qsTr("Light") : qsTr("Dark")
            }

            UI.ListRow {
                iconName: "update"
                title: qsTr("Automatic updates")
                status: Privacy.updateChecks ? qsTr("On") : qsTr("Off")
            }
        }
    }

    buttons: [
        UI.Button {
            text: qsTr("Back")
            enabled: !page.busyLaunch
            onClicked: page.back()
        },
        UI.Button {
            id: launchButton
            text: page.busyLaunch ? qsTr("Launching...") : qsTr("Launch FeatherOS")
            kind: "primary"
            busy: page.busyLaunch
            enabled: !page.busyLaunch
            onClicked: page.launch()
        }
    ]
}
