import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 6: License agreement.
StepPage {
    id: page

    signal next()
    signal back()
    signal acceptanceChanged(bool accepted)

    property bool accepted: false

    gap: 18
    title: qsTr("License agreement")
    subtitle: qsTr("Please review and accept the FeatherOS open-source license terms before creating your account.")
    note: accepted ? qsTr("Thank you. Press Continue to create your local user account.") : qsTr("Tick the box below to accept the license terms and continue.")
    Component.onCompleted: focusQuietly(acceptBox)

    UI.Card {
        Layout.fillWidth: true
        implicitHeight: 270

        Flickable {
            id: licenseFlick
            anchors.fill: parent
            anchors.margins: 18
            contentHeight: licenseText.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: UI.ScrollBar {}

            UI.Label {
                id: licenseText
                width: licenseFlick.width - 12
                size: 13
                lineHeight: 1.45
                color: UI.Style.inkStatus
                wrapMode: Text.WordWrap
                elide: Text.ElideNone
                text: qsTr("FeatherOS Software License Agreement\n\n"
                    + "1. Free and Open-Source Software\n"
                    + "FeatherOS is built from free and open-source software components, including the Linux 7.3.4 kernel, Debian 13 packages, KDE Plasma desktop components, and FeatherOS system utilities. System components are licensed under the GNU General Public License (GPL v2/v3), LGPL, Apache 2.0, MIT, or BSD licenses. Full license texts for every installed package are located in /usr/share/doc/*/copyright.\n\n"
                    + "2. Privacy and Local Execution\n"
                    + "FeatherOS does not require an online account, does not assign an advertising identifier, and runs its built-in AI models locally on your device. Optional internet connections are used only when you explicitly request software updates, app installations, or time zone lookups.\n\n"
                    + "3. Hardware Firmware and Third-Party Software\n"
                    + "Redistributable hardware firmware packages (such as Wi-Fi and GPU microcode) and third-party applications installed via Flathub or Windows compatibility layers are governed by their respective licenses.\n\n"
                    + "4. No Warranty\n"
                    + "FeatherOS is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.")
            }
        }
    }

    UI.CheckBox {
        id: acceptBox
        text: qsTr("I have read and accept the FeatherOS license terms")
        checked: page.accepted
        onToggled: {
            page.accepted = checked;
            page.acceptanceChanged(checked);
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
            enabled: page.accepted
            onClicked: page.next()
        }
    ]
}
