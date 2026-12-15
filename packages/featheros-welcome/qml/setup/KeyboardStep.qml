import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 4: Keyboard layout selection with live typing test.
StepPage {
    id: page

    signal next()
    signal back()

    property bool applying: false
    property string applyError: ""

    function narrowed(list, query, current) {
        const words = query.toLowerCase().split(/\s+/).filter(word => word.length > 0);
        if (words.length === 0) {
            return list;
        }
        return list.filter(entry => {
            const names = (entry.search || entry.text).toLowerCase();
            return entry.value === current || words.every(word => names.includes(word));
        });
    }

    gap: 18
    title: qsTr("Keyboard layout")
    subtitle: qsTr("Select the keyboard layout printed on your keys. It will be configured for your desktop session.")
    note: applyError.length > 0 ? applyError : qsTr("You can add extra keyboard layouts later in Settings > Time and language.")
    noteColor: applyError.length > 0 ? UI.Style.warning : UI.Style.inkMuted
    Component.onCompleted: focusQuietly(continueButton)

    Connections {
        target: FirstBoot
        function onKeyboardApplied(ok, message) {
            if (!page.applying) {
                return;
            }
            page.applying = false;
            if (ok) {
                page.next();
            } else {
                page.applyError = message;
            }
        }
        function onKeyboardChanged() {
            page.applyError = "";
        }
    }

    UI.Card {
        Layout.fillWidth: true

        Item {
            width: parent.width
            implicitHeight: kbCol.implicitHeight + 36

            ColumnLayout {
                id: kbCol
                x: 18
                y: 18
                width: parent.width - 36
                spacing: 12

                UI.Label {
                    text: qsTr("Layout")
                    font.weight: UI.Style.weightMedium
                }

                UI.SearchField {
                    id: kbSearch
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search keyboard layouts (e.g., US, UK, Indian, German)")
                    onAccepted: { kbBox.forceActiveFocus(); kbBox.popup.open(); }
                    onDownPressed: { kbBox.forceActiveFocus(); kbBox.popup.open(); }
                }

                UI.ComboBox {
                    id: kbBox
                    Layout.fillWidth: true
                    look: "field"
                    model: page.narrowed(FirstBoot.keyboards, kbSearch.text, FirstBoot.keyboardLayout)
                    currentIndex: model ? model.findIndex(o => o.value === FirstBoot.keyboardLayout) : -1
                    Accessible.name: qsTr("Keyboard layout")
                    onActivated: index => {
                        FirstBoot.keyboardLayout = model[index].value;
                        kbSearch.text = "";
                    }
                }

                UI.Label {
                    Layout.topMargin: 6
                    text: qsTr("Test your keyboard")
                    font.weight: UI.Style.weightMedium
                }

                UI.TextField {
                    Layout.fillWidth: true
                    size: "large"
                    placeholderText: qsTr("Type here to test keys and symbols...")
                    Accessible.name: qsTr("Test your keyboard")
                }
            }
        }
    }

    buttons: [
        UI.Button {
            text: qsTr("Back")
            enabled: !page.applying
            onClicked: page.back()
        },
        UI.Button {
            id: continueButton
            text: page.applyError.length > 0 ? qsTr("Continue anyway") : qsTr("Continue")
            kind: "primary"
            busy: page.applying
            onClicked: {
                if (page.applyError.length > 0) {
                    page.next();
                    return;
                }
                page.applying = true;
                FirstBoot.applyKeyboard();
            }
        }
    ]
}
