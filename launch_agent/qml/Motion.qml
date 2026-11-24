pragma Singleton

import QtQuick

QtObject {
    readonly property int layoutFadeOutDuration: 90
    readonly property int layoutFadeInDuration: 210
    readonly property int scrollReboundDuration: 300
    readonly property real layoutIncomingScale: 0.98
    readonly property var emphasizedDecelerate: [0.05, 0.7, 0.1, 1.0, 1.0, 1.0]
    readonly property var emphasizedAccelerate: [0.3, 0.0, 0.8, 0.15, 1.0, 1.0]
}
