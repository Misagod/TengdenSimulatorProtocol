import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtCore
import md3.Core

Window {
    id: root
    objectName: "mainWindow"

    property bool requestedCompact: width < LayoutMetrics.compactBreakpoint
    readonly property bool compactLayout: layoutTransition.displayedCompact
    readonly property int translationRevision: LanguageManager.revision
    readonly property var themeColors: {
        const revision = translationRevision;
        return [
            {
                "name": qsTr("Purple"),
                "value": "#6750a4",
                "revision": revision
            },
            {
                "name": qsTr("Blue"),
                "value": "#0061a4",
                "revision": revision
            },
            {
                "name": qsTr("Teal"),
                "value": "#006a6a",
                "revision": revision
            },
            {
                "name": qsTr("Green"),
                "value": "#386a20",
                "revision": revision
            },
            {
                "name": qsTr("Red"),
                "value": "#ba1a1a",
                "revision": revision
            }
        ];
    }

    visible: true
    width: 1100
    height: 720
    minimumWidth: LayoutMetrics.windowMinimumWidth
    minimumHeight: LayoutMetrics.windowMinimumHeight
    title: qsTr("Tengden Launch Agent")
    color: Theme.color.surface

    function connectionLabel(state) {
        switch (state) {
        case "online":
            return qsTr("Online");
        case "connecting":
            return qsTr("Connecting");
        case "handshaking":
            return qsTr("Handshaking");
        case "reconnecting":
            return qsTr("Waiting to reconnect");
        default:
            return qsTr("Offline");
        }
    }

    function connectionIcon(state) {
        return state === "online" ? "cloud_done" : "cloud_off";
    }

    function softwareStateLabel(state) {
        switch (state) {
        case "queued":
            return qsTr("Queued");
        case "starting":
            return qsTr("Starting");
        case "running":
            return qsTr("Running");
        case "stopping":
            return qsTr("Stopping");
        case "stopped":
            return qsTr("Stopped");
        case "exited":
            return qsTr("Exited");
        case "failed":
            return qsTr("Failed");
        default:
            return state;
        }
    }

    function softwareStateIcon(state) {
        return state === "running" ? "play_circle" : state === "failed" ? "error" : state === "stopping" ? "stop_circle" : "pending";
    }

    onWidthChanged: requestedCompact = width < LayoutMetrics.compactBreakpoint
    onClosing: function (close) {
        if (!AppController.quitting) {
            close.accepted = false;
            AppController.handleWindowClose();
        }
    }

    Settings {
        id: appearanceSettings
        category: "Appearance"
        property string seedColor: "#6750a4"
    }

    Component.onCompleted: {
        requestedCompact = width < LayoutMetrics.compactBreakpoint;
        layoutTransition.settle();
        StyleManager.seedColor = appearanceSettings.seedColor;
    }

    Connections {
        target: StyleManager
        function onSeedColorChanged() {
            appearanceSettings.seedColor = StyleManager.seedColor.toString();
        }
    }

    Binding {
        target: StyleManager
        property: "isDarkTheme"
        value: Application.styleHints.colorScheme === Qt.Dark
    }

    Connections {
        target: AppController
        function onExitConfirmationRequested() {
            exitDialog.open();
        }
    }

    Item {
        id: appBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 56

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 20
            spacing: 12

            Text {
                Layout.fillWidth: true
                text: qsTr("Tengden Launch Agent")
                elide: Text.ElideRight
                color: Theme.color.onSurfaceVariantColor
                font.family: Theme.typography.titleSmall.family
                font.pixelSize: Theme.typography.titleSmall.size
                font.weight: Font.Bold
            }

            IconButton {
                id: languageButton
                objectName: "languageButton"
                icon: "language"
                type: "standard"
                Accessible.name: qsTr("Choose language")
                QQC.ToolTip.visible: hovered
                QQC.ToolTip.text: Accessible.name
                onClicked: languageDialog.open()
            }

            IconButton {
                id: themeColorButton
                objectName: "themeColorButton"
                icon: "palette"
                type: "standard"
                Accessible.name: qsTr("Choose theme color")
                QQC.ToolTip.visible: hovered
                QQC.ToolTip.text: Accessible.name
                onClicked: themeColorDialog.open()
            }

            IconButton {
                id: logButton
                objectName: "logButton"
                icon: "folder_open"
                type: "standard"
                Accessible.name: qsTr("Open log folder")
                QQC.ToolTip.visible: hovered
                QQC.ToolTip.text: Accessible.name
                onClicked: AppController.openLogDirectory()
            }
        }
    }

    RowLayout {
        id: mainContent
        objectName: "mainContent"
        anchors.top: appBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: LayoutMetrics.windowMargin
        anchors.topMargin: 0
        spacing: LayoutMetrics.paneSpacing

        Rectangle {
            id: statusPane
            objectName: "statusPane"
            visible: !root.compactLayout
            Layout.preferredWidth: LayoutMetrics.statusPaneWidth
            Layout.fillHeight: true
            radius: Theme.shape.cornerExtraLarge
            color: Theme.color.surfaceContainerLow

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 24
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    radius: 18
                    color: Theme.color.primaryContainer

                    Text {
                        anchors.centerIn: parent
                        text: root.connectionIcon(AgentModel.connectionState)
                        font.family: Theme.iconFont.name
                        font.pixelSize: 28
                        color: Theme.color.onPrimaryContainerColor
                    }
                }

                Text {
                    Layout.topMargin: 8
                    text: qsTr("Agent status")
                    color: Theme.color.onSurfaceVariantColor
                    font.family: Theme.typography.labelLarge.family
                    font.pixelSize: Theme.typography.labelLarge.size
                }

                Text {
                    text: root.connectionLabel(AgentModel.connectionState)
                    color: Theme.color.onSurfaceColor
                    font.family: Theme.typography.titleLarge.family
                    font.pixelSize: Theme.typography.titleLarge.size
                    font.weight: Theme.typography.titleLarge.weight
                }

                Text {
                    Layout.fillWidth: true
                    text: AgentModel.serverAddress
                    elide: Text.ElideMiddle
                    color: Theme.color.onSurfaceVariantColor
                    font.family: Theme.typography.bodyMedium.family
                    font.pixelSize: Theme.typography.bodyMedium.size
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.bottomMargin: 8
                    Layout.preferredHeight: 1
                    color: Theme.color.outlineVariant
                }

                Text {
                    text: qsTr("Host ID")
                    color: Theme.color.onSurfaceVariantColor
                    font.family: Theme.typography.labelMedium.family
                    font.pixelSize: Theme.typography.labelMedium.size
                }
                Text {
                    text: AgentModel.hostId
                    color: Theme.color.onSurfaceColor
                    font.family: Theme.typography.titleLarge.family
                    font.pixelSize: Theme.typography.titleLarge.size
                }

                Text {
                    Layout.topMargin: 8
                    text: qsTr("Running instances")
                    color: Theme.color.onSurfaceVariantColor
                    font.family: Theme.typography.labelMedium.family
                    font.pixelSize: Theme.typography.labelMedium.size
                }
                Text {
                    text: AgentModel.softwareCount
                    color: Theme.color.primary
                    font.family: Theme.typography.headlineLarge.family
                    font.pixelSize: Theme.typography.headlineLarge.size
                }

                Item {
                    Layout.fillHeight: true
                }

                Button {
                    Layout.fillWidth: true
                    text: qsTr("Open log folder")
                    icon: "folder_open"
                    type: "filledTonal"
                    onClicked: AppController.openLogDirectory()
                }
            }
        }

        Rectangle {
            id: contentPane
            objectName: "contentPane"
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.shape.cornerExtraLarge
            color: Theme.color.surfaceContainerLowest
            clip: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: LayoutMetrics.pageMargin
                spacing: 16

                Card {
                    visible: root.compactLayout
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 104 : 0
                    radius: Theme.shape.cornerLarge
                    color: Theme.color.surfaceContainer

                    RowLayout {
                        anchors.fill: parent
                        spacing: 16

                        Rectangle {
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 48
                            radius: 16
                            color: Theme.color.primaryContainer
                            Text {
                                anchors.centerIn: parent
                                text: root.connectionIcon(AgentModel.connectionState)
                                font.family: Theme.iconFont.name
                                font.pixelSize: 24
                                color: Theme.color.onPrimaryContainerColor
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: root.connectionLabel(AgentModel.connectionState)
                                color: Theme.color.onSurfaceColor
                                font.family: Theme.typography.titleMedium.family
                                font.pixelSize: Theme.typography.titleMedium.size
                                font.weight: Theme.typography.titleMedium.weight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Host %1 · %2").arg(AgentModel.hostId).arg(AgentModel.serverAddress)
                                elide: Text.ElideMiddle
                                color: Theme.color.onSurfaceVariantColor
                                font.family: Theme.typography.bodySmall.family
                                font.pixelSize: Theme.typography.bodySmall.size
                            }
                        }
                        Text {
                            text: AgentModel.softwareCount
                            color: Theme.color.primary
                            font.family: Theme.typography.headlineMedium.family
                            font.pixelSize: Theme.typography.headlineMedium.size
                        }
                        Text {
                            text: qsTr("instances")
                            color: Theme.color.onSurfaceVariantColor
                            font.family: Theme.typography.bodySmall.family
                            font.pixelSize: Theme.typography.bodySmall.size
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: qsTr("Running software")
                            color: Theme.color.onSurfaceColor
                            font.family: Theme.typography.titleLarge.family
                            font.pixelSize: Theme.typography.titleLarge.size
                            font.weight: Theme.typography.titleLarge.weight
                        }
                        Text {
                            text: qsTr("Software instances currently managed by Agent")
                            color: Theme.color.onSurfaceVariantColor
                            font.family: Theme.typography.bodyMedium.family
                            font.pixelSize: Theme.typography.bodyMedium.size
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ListView {
                        id: softwareList
                        objectName: "softwareList"
                        anchors.fill: parent
                        spacing: 12
                        clip: true
                        model: AgentModel
                        boundsBehavior: Flickable.StopAtBounds

                        delegate: Card {
                            required property string name
                            required property double softwareId
                            required property string shortCommandId
                            required property string path
                            required property string arguments
                            required property string softwareState
                            required property var pid
                            required property string reason

                            width: softwareList.width
                            height: reason.length > 0 ? 80 : 106
                            radius: Theme.shape.cornerLarge
                            color: Theme.color.surfaceContainer

                            RowLayout {
                                anchors.fill: parent
                                spacing: 16

                                Rectangle {
                                    Layout.preferredWidth: 48
                                    Layout.preferredHeight: 48
                                    Layout.alignment: Qt.AlignCenter
                                    radius: 16
                                    color: softwareState === "failed" ? Theme.color.errorContainer : Theme.color.secondaryContainer
                                    Text {
                                        anchors.centerIn: parent
                                        text: root.softwareStateIcon(softwareState)
                                        font.family: Theme.iconFont.name
                                        font.pixelSize: 24
                                        color: softwareState === "failed" ? Theme.color.onErrorContainerColor : Theme.color.onSecondaryContainerColor
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 7

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            Layout.fillWidth: true
                                            text: name
                                            elide: Text.ElideRight
                                            color: Theme.color.onSurfaceColor
                                            font.family: Theme.typography.titleMedium.family
                                            font.pixelSize: Theme.typography.titleMedium.size
                                            font.weight: Theme.typography.titleMedium.weight
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: path
                                        elide: Text.ElideMiddle
                                        color: Theme.color.onSurfaceVariantColor
                                        font.family: Theme.typography.bodyMedium.family
                                        font.pixelSize: Theme.typography.bodyMedium.size
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 18
                                        Text {
                                            text: qsTr("Software ID  %1").arg(softwareId)
                                            color: Theme.color.onSurfaceVariantColor
                                            font.family: Theme.typography.bodySmall.family
                                            font.pixelSize: Theme.typography.bodySmall.size
                                        }
                                        Text {
                                            text: qsTr("Command  %1").arg(shortCommandId)
                                            color: Theme.color.onSurfaceVariantColor
                                            font.family: Theme.typography.bodySmall.family
                                            font.pixelSize: Theme.typography.bodySmall.size
                                        }
                                        Text {
                                            text: pid === undefined || pid === null ? qsTr("PID  —") : qsTr("PID  %1").arg(pid)
                                            color: Theme.color.onSurfaceVariantColor
                                            font.family: Theme.typography.bodySmall.family
                                            font.pixelSize: Theme.typography.bodySmall.size
                                        }
                                        Item {
                                            Layout.fillWidth: true
                                        }
                                    }

                                    Text {
                                        visible: reason.length > 0
                                        Layout.fillWidth: true
                                        text: reason
                                        elide: Text.ElideRight
                                        color: Theme.color.error
                                        font.family: Theme.typography.bodySmall.family
                                        font.pixelSize: Theme.typography.bodySmall.size
                                    }
                                }
                            }
                        }
                    }

                    Column {
                        anchors.centerIn: parent
                        spacing: 12
                        visible: AgentModel.softwareCount === 0

                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 72
                            height: 72
                            radius: 24
                            color: Theme.color.surfaceContainer
                            Text {
                                anchors.centerIn: parent
                                text: "inventory_2"
                                font.family: Theme.iconFont.name
                                font.pixelSize: 36
                                color: Theme.color.onSurfaceVariantColor
                            }
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("No software is currently running")
                            color: Theme.color.onSurfaceVariantColor
                            font.family: Theme.typography.bodyLarge.family
                            font.pixelSize: Theme.typography.bodyLarge.size
                        }
                    }
                }
            }
        }
    }

    ResponsiveLayoutTransition {
        id: layoutTransition
        target: mainContent
        active: root.visible
        compact: root.requestedCompact
    }

    Dialog {
        id: languageDialog
        objectName: "languageDialog"
        title: qsTr("Choose language")
        icon: "language"
        acceptText: qsTr("Done")
        showRejectButton: false

        ColumnLayout {
            width: parent.width
            spacing: 0

            RadioButton {
                objectName: "systemLanguageOption"
                Layout.fillWidth: true
                text: qsTr("Follow system")
                checked: LanguageManager.currentLanguage === "system"
                onClicked: LanguageManager.setLanguage("system")
            }

            RadioButton {
                objectName: "chineseLanguageOption"
                Layout.fillWidth: true
                text: qsTr("Simplified Chinese")
                checked: LanguageManager.currentLanguage === "zh_CN"
                onClicked: LanguageManager.setLanguage("zh_CN")
            }

            RadioButton {
                objectName: "englishLanguageOption"
                Layout.fillWidth: true
                text: "English"
                checked: LanguageManager.currentLanguage === "en"
                onClicked: LanguageManager.setLanguage("en")
            }
        }
    }

    Dialog {
        id: themeColorDialog
        title: qsTr("Choose theme color")
        text: qsTr("Choose a seed color to generate the Material Design 3 color scheme.")
        icon: "palette"
        acceptText: qsTr("Done")
        showRejectButton: false

        RowLayout {
            width: parent.width
            spacing: 8

            Repeater {
                model: root.themeColors

                Item {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredHeight: 56
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name

                    Rectangle {
                        id: colorSwatch
                        anchors.centerIn: parent
                        width: 44
                        height: 44
                        radius: 22
                        color: modelData.value
                        border.width: StyleManager.seedColor.toString().toLowerCase() === modelData.value ? 3 : 1
                        border.color: StyleManager.seedColor.toString().toLowerCase() === modelData.value ? Theme.color.onSurfaceColor : Theme.color.outline

                        Text {
                            anchors.centerIn: parent
                            visible: StyleManager.seedColor.toString().toLowerCase() === modelData.value
                            text: "check"
                            font.family: Theme.iconFont.name
                            font.pixelSize: 22
                            color: "white"
                        }

                        Ripple {
                            anchors.fill: parent
                            clipRadius: parent.radius
                            rippleColor: "white"
                            onClicked: StyleManager.seedColor = modelData.value
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: exitDialog
        title: qsTr("Exit Launch Agent?")
        text: qsTr("Exiting stops all software currently managed by Agent. Close the window to keep Agent running in the system tray.")
        icon: "warning"
        acceptText: qsTr("Stop and exit")
        rejectText: qsTr("Cancel")
        onAccepted: AppController.confirmExit()
    }
}
