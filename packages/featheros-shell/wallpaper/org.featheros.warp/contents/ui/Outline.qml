import QtQuick
import QtQuick.Shapes

// The logo's W and diamond as a white stroke, never filled, on a layer of
// its own for OpacityMask to cut the spectrum with. Sizes are in the logo's
// units; `pad` is the room left around the path's bounds.
Item {
    id: outline

    property real unit: 1
    property real pad: 0
    property real lineWidth: 1

    visible: false
    layer.enabled: true
    // Shape's default renderer leaves edges aliased; this one keeps its
    // mitred corners exact, so the layer smooths them instead.
    layer.samples: 4

    Shape {
        x: (outline.pad - 23.66) * outline.unit
        y: (outline.pad - 17) * outline.unit

        ShapePath {
            scale: Qt.size(outline.unit, outline.unit)
            fillColor: "transparent"
            strokeColor: "white"
            strokeWidth: outline.lineWidth * outline.unit
            joinStyle: ShapePath.MiterJoin
            // SVG's default. The W's tips meet at about 60 degrees, which
            // needs a limit of 2; at Qt's default of 2 they could bevel.
            miterLimit: 4

            PathSvg {
                path: "M142 18C109 20 82 39 71 71C80 66 92 64 101 64C85 72 72 85 66 101L56 118L63 120L74 102C98 102 122 86 133 59C123 61 115 62 109 62C125 51 138 35 142 18Z M44 26L48.5 36.2L58.5 40.5L48.5 44.8L44 55L39.5 44.8L29.5 40.5L39.5 36.2Z"
            }
        }
    }
}
