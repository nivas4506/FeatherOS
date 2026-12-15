import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 8: Password or PIN setup, then creates the local account atomically.
StepPage {
    id: page

    signal next()
    signal back()
    signal accountSaved(string signature)

    property string realName: ""
    property string computerName: FirstBoot.suggestedComputerName
    property string picture: ""
    property string madeWith: ""
    property bool pinMode: false

    readonly property string state: FirstBoot.state
    readonly property bool working: state === "creating"
    readonly property string choices: JSON.stringify([realName, computerName, secretField.text, diskSignIn.checked, hintField.text, picture, pinMode])

    readonly property bool secretFormatOk: pinMode
        ? /^\d{4,8}$/.test(secretField.text)
        : secretField.text.length > 0
    readonly property bool mismatch: confirmField.text.length > 0 && confirmField.text !== secretField.text
    readonly property bool hintBad: hintField.text.length > 0 && secretField.text.length > 0 && hintField.text.indexOf(secretField.text) >= 0
    readonly property bool ready: realName.length > 0 && FirstBoot.validComputerName(computerName)
                                  && secretFormatOk && confirmField.text === secretField.text && !hintBad

    gap: 18
    title: qsTr("Password or PIN")
    subtitle: qsTr("Protect your account and authorize software installs and system settings.")
    note: state === "failed" ? FirstBoot.error
        : working ? qsTr("Creating your account...")
        : hintBad ? qsTr("The hint can't contain your password or PIN.")
        : pinMode ? qsTr("Enter a 4 to 8 digit numeric PIN.")
        : qsTr("You can change your sign-in method later in Settings > Accounts.")
    noteColor: state === "failed" || hintBad ? UI.Style.danger : UI.Style.inkMuted
    Component.onCompleted: secretField.forceActiveFocus()

    Connections {
        target: FirstBoot
        function onAccountCreated() {
            page.madeWith = page.choices;
            page.accountSaved(page.choices);
            page.next();
        }
    }

    function submit() {
        if (!ready || working) {
            return;
        }
        if (FirstBoot.state === "created" && madeWith === choices) {
            page.next();
            return;
        }
        FirstBoot.createAccount(realName, computerName, secretField.text, diskSignIn.checked, hintField.text, picture);
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        enabled: !page.working

        UI.ChoiceCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            title: qsTr("Password")
            description: qsTr("Letters, numbers, and symbols")
            checked: !page.pinMode
            onClicked: {
                if (page.pinMode) {
                    page.pinMode = false;
                    secretField.text = "";
                    confirmField.text = "";
                    secretField.forceActiveFocus();
                }
            }
        }

        UI.ChoiceCard {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            title: qsTr("Quick PIN")
            description: qsTr("4 to 8 digit numeric code")
            checked: page.pinMode
            onClicked: {
                if (!page.pinMode) {
                    page.pinMode = true;
                    secretField.text = "";
                    confirmField.text = "";
                    secretField.forceActiveFocus();
                }
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 18
        rowSpacing: 12
        enabled: !page.working

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 6

            UI.Label {
                text: page.pinMode ? qsTr("PIN (4–8 digits)") : qsTr("Password")
                font.weight: UI.Style.weightMedium
            }

            UI.TextField {
                id: secretField
                Layout.fillWidth: true
                size: "large"
                revealable: true
                maximumLength: page.pinMode ? 8 : 128
                UI.NoPaste {}
                error: page.pinMode && secretField.text.length > 0 && !page.secretFormatOk
                Accessible.name: page.pinMode ? qsTr("PIN") : qsTr("Password")
                onAccepted: page.submit()
            }

            StrengthLine {
                Layout.fillWidth: true
                Layout.topMargin: 4
                visible: !page.pinMode && secretField.text.length > 0
                password: secretField.text
                names: [page.realName]
            }

            UI.Label {
                Layout.fillWidth: true
                visible: page.pinMode
                text: secretField.text.length > 0 && !page.secretFormatOk
                    ? qsTr("PIN must be 4 to 8 digits (0–9 only).")
                    : qsTr("Digits only, easy to type at sign-in.")
                size: 12
                color: secretField.text.length > 0 && !page.secretFormatOk ? UI.Style.danger : UI.Style.inkMuted
                wrapMode: Text.WordWrap
                elide: Text.ElideNone
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 6

            UI.Label {
                text: qsTr("Type it again")
                font.weight: UI.Style.weightMedium
            }

            UI.TextField {
                id: confirmField
                Layout.fillWidth: true
                size: "large"
                revealable: true
                maximumLength: page.pinMode ? 8 : 128
                UI.NoPaste {}
                error: page.mismatch && !activeFocus
                Accessible.name: qsTr("Confirm password or PIN")
                onAccepted: page.submit()
            }

            UI.Label {
                Layout.fillWidth: true
                visible: page.mismatch
                text: page.pinMode ? qsTr("The PINs don't match.") : qsTr("The passwords don't match.")
                size: 12
                color: !confirmField.activeFocus ? UI.Style.danger : UI.Style.inkMuted
                wrapMode: Text.WordWrap
                elide: Text.ElideNone
            }
        }
    }

    UI.Card {
        Layout.fillWidth: true
        enabled: !page.working

        Column {
            width: parent.width

            UI.ListRow {
                visible: FirstBoot.encrypted
                minHeight: 60
                title: qsTr("Use my disk password to sign in")
                description: qsTr("One password at start-up instead of two. You'll go straight to the desktop after unlocking.")

                UI.Toggle {
                    id: diskSignIn
                    anchors.verticalCenter: parent.verticalCenter
                    checked: FirstBoot.encrypted
                    Accessible.name: qsTr("Use my disk password to sign in")
                }
            }

            UI.ListRow {
                minHeight: 60
                title: qsTr("Hint")
                description: qsTr("Shown on the sign-in screen after a wrong attempt")

                UI.TextField {
                    id: hintField
                    width: 220
                    anchors.verticalCenter: parent.verticalCenter
                    placeholderText: qsTr("Optional")
                    maximumLength: 200
                    error: page.hintBad
                    Accessible.name: qsTr("Hint")
                }
            }
        }
    }

    buttons: [
        UI.Button {
            text: qsTr("Back")
            enabled: !page.working
            onClicked: page.back()
        },
        UI.Button {
            text: qsTr("Continue")
            kind: "primary"
            enabled: page.ready
            busy: page.working
            onClicked: page.submit()
        }
    ]
}
