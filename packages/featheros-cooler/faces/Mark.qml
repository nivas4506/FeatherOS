import QtQuick
import QtQuick.Shapes

// The FeatherOS mark as the board draws it: two shapes in a 150 unit box.
Item {
    id: mark

    property real size: 38
    property color colour: "#ffffff"

    width: size
    height: size
    opacity: 0.95

    Shape {
        x: -18 * mark.size / 150
        y: 10.5 * mark.size / 150
        scale: mark.size / 150
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillColor: mark.colour
            PathSvg { path: "M142 18C109 20 82 39 71 71C80 66 92 64 101 64C85 72 72 85 66 101L56 118L63 120L74 102C98 102 122 86 133 59C123 61 115 62 109 62C125 51 138 35 142 18Z" }
        }

        ShapePath {
            strokeColor: "transparent"
            fillColor: mark.colour
            PathSvg { path: "M44 26L48.5 36.2L58.5 40.5L48.5 44.8L44 55L39.5 44.8L29.5 40.5L39.5 36.2Z" }
        }
    }
}
