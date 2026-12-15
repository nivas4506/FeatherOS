import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Templates as T
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 7: User account creation (name, computer name, avatar).
// Password or PIN is configured next in Step 8 (SecurityAuthStep.qml),
// which creates the account atomically.
StepPage {
    id: page

    signal next()
    signal back()
    signal saved(string realName, string computerName, string picture)

    property string realName: ""
    property string computerName: FirstBoot.suggestedComputerName
    property string picture: FirstBoot.pictures.length > 0 ? FirstBoot.pictures[0] : ""

    readonly property bool nameOk: nameField.text.trim().length > 0 && !/[:,=\\]/.test(nameField.text)
    readonly property bool computerOk: FirstBoot.validComputerName(computerField.text)
    readonly property bool ready: nameOk && computerOk

    readonly property string derivedUsername: {
        const first = nameField.text.trim().split(/\s+/)[0] || "";
        const cleaned = first.normalize("NFKD").toLowerCase().replace(/[^a-z0-9]/g, "");
        if (cleaned.length === 0) {
            return "";
        }
        return /^[a-z]/.test(cleaned) ? cleaned.slice(0, 28) : ("user" + cleaned).slice(0, 28);
    }

    gap: 18
    title: qsTr("Create your account")
    subtitle: qsTr("This account lives on this computer only. FeatherOS never asks you to sign in online.")
    note: qsTr("You'll set your password or quick PIN in the next step.")
    Component.onCompleted: nameField.forceActiveFocus()

    function persist() {
        page.saved(nameField.text.trim(), computerField.text.trim(), page.picture);
    }

    function proceed() {
        if (!ready) {
            return;
        }
        persist();
        page.next();
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 24

        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            spacing: 10

            Item {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 88
                implicitHeight: 88

                Image {
                    id: avatar
                    anchors.fill: parent
                    source: page.picture.length > 0 ? "file://" + page.picture : ""
                    sourceSize: Qt.size(176, 176)
                    fillMode: Image.PreserveAspectCrop
                    visible: false
                    layer.enabled: true
                }

                Rectangle {
                    id: circle
                    anchors.fill: parent
                    radius: 44
                    visible: false
                    layer.enabled: true
                }

                MultiEffect {
                    anchors.fill: parent
                    source: avatar
                    maskEnabled: true
                    maskSource: circle
                    visible: page.picture.length > 0
                }

                Rectangle {
                    anchors.fill: parent
                    radius: 44
                    visible: page.picture.length === 0
                    color: UI.Style.surfaceTile

                    UI.Icon {
                        anchors.centerIn: parent
                        name: "avatar"
                        size: 40
                        color: UI.Style.iconMuted
                    }
                }
            }

            UI.LinkButton {
                Layout.alignment: Qt.AlignHCenter
                visible: FirstBoot.pictures.length > 1
                text: qsTr("Choose picture")
                onClicked: pictureDialog.open()
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 16

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                UI.Label {
                    text: qsTr("Your name")
                    font.weight: UI.Style.weightMedium
                }

                UI.TextField {
                    id: nameField
                    Layout.fillWidth: true
                    size: "large"
                    text: page.realName
                    maximumLength: 100
                    placeholderText: qsTr("e.g., Alex Morgan")
                    error: nameField.text.length > 0 && !page.nameOk
                    Accessible.name: qsTr("Your name")
                    onAccepted: page.proceed()
                }

                UI.Label {
                    Layout.fillWidth: true
                    text: nameField.text.length > 0 && !page.nameOk
                        ? qsTr("A name can't contain a colon, comma, equals sign or backslash.")
                        : page.derivedUsername.length > 0
                        ? qsTr("Sign-in username: %1").arg(page.derivedUsername)
                        : qsTr("Shown on the sign-in screen and Start menu.")
                    size: 12
                    color: nameField.text.length > 0 && !page.nameOk ? UI.Style.danger : UI.Style.inkMuted
                    wrapMode: Text.WordWrap
                    elide: Text.ElideNone
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                UI.Label {
                    text: qsTr("Computer name")
                    font.weight: UI.Style.weightMedium
                }

                UI.TextField {
                    id: computerField
                    Layout.fillWidth: true
                    size: "large"
                    text: page.computerName
                    maximumLength: 63
                    error: !page.computerOk
                    Accessible.name: qsTr("Computer name")
                    onAccepted: page.proceed()
                }

                UI.Label {
                    Layout.fillWidth: true
                    text: page.computerOk
                        ? qsTr("How this computer appears on your local network.")
                        : qsTr("Use letters, numbers and hyphens, not starting or ending with a hyphen.")
                    size: 12
                    color: page.computerOk ? UI.Style.inkMuted : UI.Style.danger
                    wrapMode: Text.WordWrap
                    elide: Text.ElideNone
                }
            }
        }
    }

    UI.Dialog {
        id: pictureDialog
        title: qsTr("Choose a picture")
        text: qsTr("You can use one of your own photos later, in Settings > Accounts.")

        Flow {
            Layout.fillWidth: true
            width: 5 * 64 + 4 * 12
            spacing: 12

            Repeater {
                model: FirstBoot.pictures

                T.AbstractButton {
                    id: choice
                    required property string modelData
                    width: 64
                    height: 64
                    hoverEnabled: true
                    Accessible.name: modelData.split("/").pop().replace(".png", "")
                    onClicked: {
                        page.picture = modelData;
                        pictureDialog.close();
                    }

                    Image {
                        id: thumb
                        anchors.fill: parent
                        source: "file://" + choice.modelData
                        sourceSize: Qt.size(128, 128)
                        fillMode: Image.PreserveAspectCrop
                        visible: false
                        layer.enabled: true
                    }

                    Rectangle {
                        id: thumbMask
                        anchors.fill: parent
                        radius: 32
                        visible: false
                        layer.enabled: true
                    }

                    MultiEffect {
                        anchors.fill: parent
                        source: thumb
                        maskEnabled: true
                        maskSource: thumbMask
                    }

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -3
                        radius: 35
                        color: "transparent"
                        border.width: 2
                        border.color: page.picture === choice.modelData ? UI.Style.accent : choice.hovered ? UI.Style.borderControl : "transparent"
                    }

                    UI.FocusRing {
                        visible: choice.visualFocus
                        targetRadius: 32
                    }
                }
            }
        }

        buttons: [
            UI.Button {
                text: qsTr("Close")
                onClicked: pictureDialog.close()
            }
        ]
    }

    buttons: [
        UI.Button {
            text: qsTr("Back")
            onClicked: {
                page.persist();
                page.back();
            }
        },
        UI.Button {
            text: qsTr("Continue")
            kind: "primary"
            enabled: page.ready
            onClicked: page.proceed()
        }
    ]
}
