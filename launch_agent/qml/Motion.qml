pragma Singleton

import QtQuick

QtObject {
    readonly property int scrollReboundDuration: 300
    readonly property var emphasizedDecelerate: [0.05, 0.7, 0.1, 1.0, 1.0, 1.0]
}
