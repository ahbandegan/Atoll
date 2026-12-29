import QtQuick
import QtQuick.Effects

// GPU-accelerated true rounded-corner image (prevents 90-degree square corners sticking out of rounded Rectangles)
Item {
    id: root

    property url source: ""
    property real radius: 10
    property int fillMode: Image.PreserveAspectCrop
    property bool asynchronous: true
    property bool mipmap: true
    readonly property int status: img.status

    Image {
        id: img
        anchors.fill: parent
        source: root.source
        fillMode: root.fillMode
        asynchronous: root.asynchronous
        mipmap: root.mipmap
        visible: false
    }

    Rectangle {
        id: maskRect
        anchors.fill: parent
        radius: root.radius
        visible: false
        layer.enabled: true
        layer.smooth: true
    }

    MultiEffect {
        anchors.fill: parent
        source: img
        maskEnabled: true
        maskSource: maskRect
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1.0
        visible: img.status === Image.Ready
    }
}
