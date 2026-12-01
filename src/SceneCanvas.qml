import QtQuick
import Omacalc 1.0

// The 3D view with its mouse handling: drag to turn it, scroll or pinch to
// zoom, double-click to reset. It turns slowly by itself until touched, and
// runs `phase` from 0 to 1 over and over for scenes that move.
Rectangle {
    id: canvas

    property alias scene: view.scene
    property alias showLabels: view.showLabels
    property bool animated: false
    property real phase: 0
    property bool spinning: true
    property string caption
    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property int fontPixelSize: 12

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }

    color: pageColor
    border.width: 1
    border.color: mixColors(pageColor, inkColor, 0.16)
    radius: 8
    clip: true

    SceneView {
        id: view
        anchors.fill: parent
        anchors.margins: 1
        backgroundColor: canvas.pageColor
        inkColor: canvas.inkColor
        fontPixelSize: canvas.fontPixelSize
    }

    // Only while it can be seen, so a hidden mode costs nothing.
    readonly property bool live: visible && width > 0 && Qt.application.state === Qt.ApplicationActive

    // One clock for both the turning and the motion, at 30 frames a
    // second: each tick redraws once, which leaves the rest of the window
    // free to answer typing and scrolling at once.
    Timer {
        interval: 33
        repeat: true
        running: canvas.live && (canvas.animated || (canvas.spinning && !area.pressed))
        onTriggered: {
            if (canvas.animated)
                canvas.phase = (canvas.phase + interval / 3200) % 1;
            if (canvas.spinning && !area.pressed)
                view.yaw += 0.35;
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        preventStealing: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        property point last

        onPressed: function(mouse) {
            last = Qt.point(mouse.x, mouse.y);
            canvas.spinning = false;
        }
        onPositionChanged: function(mouse) {
            view.rotateBy(mouse.x - last.x, mouse.y - last.y);
            last = Qt.point(mouse.x, mouse.y);
        }
        onDoubleClicked: view.resetView()
        onWheel: function(wheel) {
            view.zoom = view.zoom * Math.pow(1.12, wheel.angleDelta.y / 120);
        }
    }

    PinchHandler {
        target: null
        property real previous: 1
        onActiveChanged: previous = 1
        onActiveScaleChanged: {
            view.zoom = view.zoom * activeScale / previous;
            previous = activeScale;
        }
    }

    Text {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 12
        width: parent.width * 0.7
        visible: canvas.caption !== ""
        text: canvas.caption
        wrapMode: Text.Wrap
        color: canvas.mixColors(canvas.pageColor, canvas.inkColor, 0.55)
        font.family: "iA Writer Mono S"
        font.pixelSize: canvas.fontPixelSize
    }

    Column {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 10
        spacing: 6

        Repeater {
            model: [
                { label: "⟳", tip: qsTr("Turn by itself"), on: function() { return canvas.spinning; },
                  action: function() { canvas.spinning = !canvas.spinning; } },
                { label: "Aa", tip: qsTr("Show labels"), on: function() { return view.showLabels; },
                  action: function() { view.showLabels = !view.showLabels; } },
                { label: "+", tip: qsTr("Zoom in"), action: function() { view.zoom = view.zoom * 1.25; } },
                { label: "−", tip: qsTr("Zoom out"), action: function() { view.zoom = view.zoom / 1.25; } },
                { label: "⌂", tip: qsTr("Reset view"), action: function() { view.resetView(); } }
            ]

            Rectangle {
                // Re-read when the toggles change.
                readonly property bool active: modelData.on !== undefined
                    && (canvas.spinning, view.showLabels, modelData.on())
                width: canvas.fontPixelSize * 2.6
                height: width
                radius: Math.min(8, width * 0.25)
                color: active ? canvas.mixColors(canvas.pageColor, canvas.inkColor, 0.22)
                              : canvas.mixColors(canvas.pageColor, canvas.inkColor,
                                                 buttonHit.pressed ? 0.2 : (buttonHit.containsMouse ? 0.13 : 0.08))
                border.width: 1
                border.color: canvas.mixColors(canvas.pageColor, canvas.inkColor, active ? 0.4 : 0.18)
                Accessible.role: Accessible.Button
                Accessible.name: modelData.tip

                Text {
                    anchors.centerIn: parent
                    text: modelData.label
                    color: canvas.inkColor
                    font.family: "iA Writer Mono S"
                    font.pixelSize: canvas.fontPixelSize * (modelData.label.length > 1 ? 1.0 : 1.4)
                }

                MouseArea {
                    id: buttonHit
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: modelData.action()
                }
            }
        }
    }
}
