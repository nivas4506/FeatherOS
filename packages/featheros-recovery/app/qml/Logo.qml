import QtQuick
import QtQuick.Shapes

// The FeatherOS mark on its tile, 64px, as the recovery boards draw it.
Item {
    implicitWidth: 64
    implicitHeight: 64

    Rectangle {
        anchors.fill: parent
        anchors.margins: 1.3
        radius: 15
        color: "#0b131e"
    }

    Shape {
        // The mark's own box is 150 wide from x 18, y -10.5; it fills the
        // middle 74% of the tile.
        x: 64 * 0.13
        y: 64 * 0.13
        width: 64 * 0.74
        height: 64 * 0.74
        preferredRendererType: Shape.CurveRenderer
        transform: [
            Translate { x: -18; y: 10.5 },
            Scale { xScale: 64 * 0.74 / 150; yScale: 64 * 0.74 / 150 }
        ]

        ShapePath {
            strokeWidth: 0
            strokeColor: "transparent"
            fillGradient: LinearGradient {
                x1: 0; y1: 17; x2: 0; y2: 113
                GradientStop { position: 0; color: "#5eead4" }
                GradientStop { position: 0.55; color: "#14b8a6" }
                GradientStop { position: 1; color: "#059669" }
            }
            PathSvg { path: "M142 18C109 20 82 39 71 71C80 66 92 64 101 64C85 72 72 85 66 101L56 118L63 120L74 102C98 102 122 86 133 59C123 61 115 62 109 62C125 51 138 35 142 18Z" }
        }

        ShapePath {
            strokeWidth: 0
            strokeColor: "transparent"
            fillColor: "#fbbf24"
            PathSvg { path: "M44 26L48.5 36.2L58.5 40.5L48.5 44.8L44 55L39.5 44.8L29.5 40.5L39.5 36.2Z" }
        }
    }
}
