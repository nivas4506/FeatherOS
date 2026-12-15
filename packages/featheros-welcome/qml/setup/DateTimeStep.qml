import QtQuick
import QtQuick.Layouts
import FeatherOS.Welcome
import FeatherOS.UI as UI

// OOBE Step 10: Date and time configuration (time zone + automatic NTP sync).
StepPage {
    id: page

    signal next()
    signal back()

    property bool applying: false
    property string applyError: ""
    readonly property bool canLookUp: FirstBoot.wifi.online && FirstBoot.zoneSource !== "internet"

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
    title: qsTr("Date and time")
    subtitle: qsTr("Verify your time zone and automatic clock synchronization.")
    note: applyError.length > 0 ? applyError : qsTr("Current time updates automatically across your desktop and apps.")
    noteColor: applyError.length > 0 ? UI.Style.warning : UI.Style.inkMuted
    Component.onCompleted: focusQuietly(continueButton)

    Connections {
        target: FirstBoot
        function onZoneApplied(ok, message) {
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

    UI.Card {
        Layout.fillWidth: true
        tinted: true

        UI.ListRow {
            iconName: "clock"
            title: FirstBoot.preview.date ?? ""
            description: FirstBoot.timeZone.replace(/_/g, " ")
            status: FirstBoot.preview.time ?? ""
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 8

        UI.Label {
            text: qsTr("Time zone")
            font.weight: UI.Style.weightMedium
        }

        UI.SearchField {
            id: zoneSearch
            Layout.fillWidth: true
            placeholderText: qsTr("Search by city or country")
            onAccepted: { zoneBox.forceActiveFocus(); zoneBox.popup.open(); }
            onDownPressed: { zoneBox.forceActiveFocus(); zoneBox.popup.open(); }
        }

        UI.ComboBox {
            id: zoneBox
            Layout.fillWidth: true
            look: "field"
            model: page.narrowed(FirstBoot.zones, zoneSearch.text, FirstBoot.timeZone)
            currentIndex: model ? model.findIndex(o => o.value === FirstBoot.timeZone) : -1
            Accessible.name: qsTr("Time zone")
            onActivated: index => {
                FirstBoot.timeZone = model[index].value;
                zoneSearch.text = "";
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: page.canLookUp || FirstBoot.zoneSource === "internet" || FirstBoot.lookupState === "failed"
            spacing: 8

            UI.Label {
                Layout.fillWidth: true
                text: FirstBoot.lookupState === "failed" ? qsTr("The online service didn't answer. Pick your time zone above.")
                    : FirstBoot.zoneSource === "internet" ? qsTr("Time zone detected from your internet connection.")
                    : qsTr("Look up your time zone using an online request.")
                size: 12
                color: FirstBoot.lookupState === "failed" ? UI.Style.danger : UI.Style.inkMuted
                wrapMode: Text.WordWrap
                elide: Text.ElideNone
            }

            UI.LinkButton {
                visible: page.canLookUp
                enabled: FirstBoot.lookupState !== "busy"
                text: FirstBoot.lookupState === "busy" ? qsTr("Looking it up") : qsTr("Find it for me")
                size: 12
                onClicked: FirstBoot.findTimeZone()
            }
        }
    }

    UI.Card {
        Layout.fillWidth: true

        UI.SettingRow {
            iconName: "globe"
            title: qsTr("Set time automatically (NTP)")
            description: qsTr("Synchronize system clock with network time servers whenever online.")

            UI.Toggle {
                text: checked ? qsTr("On") : qsTr("Off")
                checked: FirstBoot.ntpEnabled
                Accessible.name: qsTr("Set time automatically")
                onToggled: FirstBoot.setNtp(checked)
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
                FirstBoot.applyTimeZone();
            }
        }
    ]
}
