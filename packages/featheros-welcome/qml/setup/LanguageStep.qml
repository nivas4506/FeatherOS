import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 2: Language selection.
StepPage {
    id: page

    signal next()
    signal back()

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
    title: qsTr("Choose your language")
    subtitle: qsTr("Pick the display language for menus, system messages, and apps.")
    note: qsTr("You can add more languages anytime in Settings > Time and language.")
    Component.onCompleted: focusQuietly(continueButton)

    UI.Card {
        Layout.fillWidth: true

        Item {
            width: parent.width
            implicitHeight: langCol.implicitHeight + 36

            ColumnLayout {
                id: langCol
                x: 18
                y: 18
                width: parent.width - 36
                spacing: 12

                UI.Label {
                    text: qsTr("Display language")
                    font.weight: UI.Style.weightMedium
                }

                UI.SearchField {
                    id: languageSearch
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search languages")
                    onAccepted: { languageBox.forceActiveFocus(); languageBox.popup.open(); }
                    onDownPressed: { languageBox.forceActiveFocus(); languageBox.popup.open(); }
                }

                UI.ComboBox {
                    id: languageBox
                    Layout.fillWidth: true
                    look: "field"
                    model: page.narrowed(FirstBoot.languages, languageSearch.text, FirstBoot.language)
                    currentIndex: model ? model.findIndex(o => o.value === FirstBoot.language) : -1
                    Accessible.name: qsTr("Display language")
                    onActivated: index => {
                        FirstBoot.language = model[index].value;
                        languageSearch.text = "";
                    }
                }

                UI.Label {
                    Layout.fillWidth: true
                    text: qsTr("Type a language name in English or its own script (for example, हिन्दी, Español, Français).")
                    size: 12
                    color: UI.Style.inkMuted
                    wrapMode: Text.WordWrap
                    elide: Text.ElideNone
                }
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
            onClicked: page.next()
        }
    ]
}
