import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import FeatherOS.UI as UI

// The 40px tile beside each system on System > Start-up disk
// (SettingsStartupDisk.dc): the FeatherOS logo on its dark tile, the Windows
// logo on blue, and a disk or a USB stick on a neutral tile for anything
// else. Every tile has the board's gloss, pale inner edge and soft shadow.
Item {
    id: tile

    // "featheros", "windows", "linux" or "usb".
    property string kind

    readonly property var fills: ({
        "featheros": { from: "#0b1f2a", to: "#060a10", end: 0.7 },
        "windows": { from: "#58b6ff", to: "#1565d8", end: 1 }
    })
    readonly property var fill: fills[kind] || { from: "#6d7484", to: "#3b404c", end: 1 }

    implicitWidth: 40
    implicitHeight: 40

    Item {
        anchors.fill: parent
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowColor: Qt.rgba(0, 0, 0, 0.55)
            shadowVerticalOffset: 5
            shadowBlur: 1.0
            blurMax: 12
        }

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeWidth: -1
                fillGradient: LinearGradient {
                    // The board's linear-gradient(150deg) across 40 by 40.
                    x1: 6.34; y1: -3.66; x2: 33.66; y2: 43.66
                    GradientStop { position: 0; color: tile.fill.from }
                    GradientStop { position: tile.fill.end; color: tile.fill.to }
                }
                PathRectangle { width: 40; height: 40; radius: 9 }
            }
        }

        // The FeatherOS mark at 25px, in the logo's own blue to rose.
        Item {
            anchors.centerIn: parent
            visible: tile.kind === "featheros"
            width: 25
            height: 25

            Shape {
                width: 150
                height: 150
                preferredRendererType: Shape.CurveRenderer
                transform: [
                    Translate { x: -18; y: 10.5 },
                    Scale { xScale: 25 / 150; yScale: 25 / 150 }
                ]

                ShapePath {
                    strokeWidth: -1
                    fillGradient: LinearGradient {
                        x1: 0; y1: 17; x2: 0; y2: 113
                        GradientStop { position: 0; color: "#5eead4" }
                        GradientStop { position: 0.55; color: "#14b8a6" }
                        GradientStop { position: 1; color: "#059669" }
                    }
                    PathSvg {
                        path: "M142 18C109 20 82 39 71 71C80 66 92 64 101 64C85 72 72 85 66 101L56 118L63 120L74 102C98 102 122 86 133 59C123 61 115 62 109 62C125 51 138 35 142 18Z"
                    }
                }

                ShapePath {
                    strokeWidth: -1
                    fillColor: "#fbbf24"
                    PathSvg {
                        path: "M44 26L48.5 36.2L58.5 40.5L48.5 44.8L44 55L39.5 44.8L29.5 40.5L39.5 36.2Z"
                    }
                }
            }
        }

        // The Windows logo: four equal panes with a small gap.
        Grid {
            anchors.centerIn: parent
            visible: tile.kind === "windows"
            columns: 2
            spacing: 1.5

            Repeater {
                model: 4

                Rectangle {
                    width: 8.5
                    height: 8.5
                    color: "#ffffff"
                }
            }
        }

        PathIcon {
            anchors.centerIn: parent
            visible: tile.kind !== "featheros" && tile.kind !== "windows"
            name: tile.kind === "usb" ? "usb" : "hard-drive"
            size: 20
            strokeWidth: 1.8
            color: "#ffffff"
        }

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeWidth: -1
                fillGradient: LinearGradient {
                    // The board's gloss, linear-gradient(160deg), gone by 42%.
                    x1: 11.23; y1: -4.1; x2: 28.77; y2: 44.1
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.28) }
                    GradientStop { position: 0.42; color: Qt.rgba(1, 1, 1, 0) }
                }
                PathRectangle { width: 40; height: 40; radius: 9 }
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: 9
            color: "transparent"
            border.width: 1.5
            border.color: Qt.rgba(1, 1, 1, 0.20)
        }
    }
}
