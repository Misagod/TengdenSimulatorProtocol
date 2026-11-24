import QtQuick

Item {
    id: root

    property Item target: null
    property bool compact: false
    property bool active: true
    property bool displayedCompact: false
    property bool initialized: false
    readonly property bool running: fadeOut.running || fadeIn.running

    visible: false
    width: 0
    height: 0

    function settle() {
        fadeOut.stop()
        fadeIn.stop()
        displayedCompact = compact
        if (target) {
            target.opacity = 1
            target.scale = 1
        }
    }

    function updateLayout() {
        if (!initialized || !target)
            return
        if (!active) {
            settle()
            return
        }
        if (compact === displayedCompact) {
            if (fadeOut.running) {
                fadeOut.stop()
                fadeIn.restart()
            }
            return
        }
        if (!fadeOut.running) {
            fadeIn.stop()
            fadeOut.start()
        }
    }

    onCompactChanged: updateLayout()
    onActiveChanged: updateLayout()
    Component.onCompleted: {
        initialized = true
        settle()
    }

    NumberAnimation {
        id: fadeOut
        target: root.target
        property: "opacity"
        to: 0
        duration: Motion.layoutFadeOutDuration
        easing.type: Easing.BezierSpline
        easing.bezierCurve: Motion.emphasizedAccelerate
        onFinished: {
            root.displayedCompact = root.compact
            root.target.scale = Motion.layoutIncomingScale
            fadeIn.start()
        }
    }

    ParallelAnimation {
        id: fadeIn
        NumberAnimation {
            target: root.target
            property: "opacity"
            to: 1
            duration: Motion.layoutFadeInDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Motion.emphasizedDecelerate
        }
        NumberAnimation {
            target: root.target
            property: "scale"
            to: 1
            duration: Motion.layoutFadeInDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Motion.emphasizedDecelerate
        }
    }
}
