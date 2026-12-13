import QtQuick
import QtQuick.Shapes
import FeatherOS.UI as UI

// The FeatherOS mark, filled, as the FeatherOS section's sidebar item and its
// summary bar draw it.
Item {
    id: mark

    property real size: 17
    property color color: UI.Style.inkAlpha(0.86, 0.86)

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 150
        height: 150
        preferredRendererType: Shape.CurveRenderer
        transform: [
            Translate { x: -18; y: 10.5 },
            Scale { xScale: mark.size / 150; yScale: mark.size / 150 }
        ]

        ShapePath {
            strokeColor: "transparent"
            fillColor: mark.color
            PathSvg {
                path: "M142 18C109 20 82 39 71 71C80 66 92 64 101 64C85 72 72 85 66 101L56 118L63 120L74 102C98 102 122 86 133 59C123 61 115 62 109 62C125 51 138 35 142 18Z"
            }
        }

        ShapePath {
            strokeColor: "transparent"
            fillColor: mark.color
            PathSvg {
                path: "M44 26L48.5 36.2L58.5 40.5L48.5 44.8L44 55L39.5 44.8L29.5 40.5L39.5 36.2Z"
            }
        }
    }
}
