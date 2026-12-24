import QtQuick
import QtQuick.Shapes
import Kryu

// Progress ring around an icon: an arc drawn once (antialiased by
// multisampling, any Qt 6) and turned by a RotationAnimator. The animator
// runs on the render thread, so the ring keeps turning evenly while Kryu is
// busy (Material's BusyIndicator repaints every frame and stuttered).
Item {
    id: root
    property bool running: false
    property real stroke: 3
    property color color: Theme.primary
    visible: running

    Shape {
        anchors.fill: parent
        layer.enabled: true
        layer.samples: 4
        layer.smooth: true
        RotationAnimator on rotation {
            from: 0; to: 360
            duration: 1100
            loops: Animation.Infinite
            running: root.running && root.visible
        }
        ShapePath {
            strokeColor: root.color
            strokeWidth: root.stroke
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            PathAngleArc {
                centerX: root.width / 2; centerY: root.height / 2
                radiusX: (Math.min(root.width, root.height) - root.stroke) / 2
                radiusY: radiusX
                startAngle: -90; sweepAngle: 270
            }
        }
    }
}
