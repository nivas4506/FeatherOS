import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 3: Country and region formats selection (applies locale).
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
    title: qsTr("Country and region")
    subtitle: qsTr("Choose the regional format for dates, numbers, currency, and measurements.")
    note: applyError.length > 0 ? applyError : qsTr("Used for local formats across apps and the Store.")
    noteColor: applyError.length > 0 ? UI.Style.warning : UI.Style.inkMuted
    Component.onCompleted: focusQuietly(continueButton)

    Connections {
        target: FirstBoot
        function onLocaleApplied(ok, message) {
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
        function onRegionChanged() {
            page.applyError = "";
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 8

        UI.Label {
            text: qsTr("Regional format")
            font.weight: UI.Style.weightMedium
        }

        UI.SearchField {
            id: formatSearch
            Layout.fillWidth: true
            placeholderText: qsTr("Search by country or region")
            onAccepted: { formatBox.forceActiveFocus(); formatBox.popup.open(); }
            onDownPressed: { formatBox.forceActiveFocus(); formatBox.popup.open(); }
        }

        UI.ComboBox {
            id: formatBox
            Layout.fillWidth: true
            look: "field"
            model: page.narrowed(FirstBoot.languages, formatSearch.text, FirstBoot.formats)
            currentIndex: model ? model.findIndex(o => o.value === FirstBoot.formats) : -1
            Accessible.name: qsTr("Regional format")
            onActivated: index => {
                FirstBoot.formats = model[index].value;
                formatSearch.text = "";
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: lookColumn.implicitHeight + 32
        radius: UI.Style.radiusMd
        color: UI.Style.surfaceRaised
        border.width: 1
        border.color: UI.Style.borderSubtle

        ColumnLayout {
            id: lookColumn
            x: 18
            y: 16
            width: parent.width - 36
            spacing: 10

            UI.Label {
                text: qsTr("How things will look")
                font.weight: UI.Style.weightSemiBold
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 6

                Repeater {
                    model: [
                        { label: qsTr("Date"), key: "date" },
                        { label: qsTr("Time"), key: "time" },
                        { label: qsTr("Numbers"), key: "numbers" },
                        { label: qsTr("Currency"), key: "currency" },
                        { label: qsTr("Measurements"), key: "measurements" }
                    ]

                    delegate: Item {
                        required property var modelData
                        required property int index
                        Layout.row: index
                        Layout.column: 0
                        Layout.preferredWidth: 140
                        implicitHeight: rowLabel.implicitHeight

                        UI.Label {
                            id: rowLabel
                            text: parent.modelData.label
                            color: UI.Style.inkAlpha(0.70, 0.64)
                        }
                    }
                }

                Repeater {
                    model: ["date", "time", "numbers", "currency", "measurements"]

                    delegate: UI.Label {
                        required property string modelData
                        required property int index
                        Layout.row: index
                        Layout.column: 1
                        Layout.fillWidth: true
                        text: FirstBoot.preview[modelData] ?? ""
                    }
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
                FirstBoot.applyLocale();
            }
        }
    ]
}
