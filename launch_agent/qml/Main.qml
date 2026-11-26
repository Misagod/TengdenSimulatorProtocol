import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Effects
import QtCore
import md3.Core

NativeChromeWindow {
    id: root
    objectName: "mainWindow"
    required property string productVersion
    required property bool startHidden

    property bool requestedCompact: width < LayoutMetrics.compactBreakpoint
    readonly property bool compactLayout: layoutTransition.displayedCompact
    property Item topBarTooltipTarget: null
    property string topBarTooltipText: ""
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

    visible: !startHidden
    width: 1100
    height: 720 + titleBarHeight
    minimumWidth: LayoutMetrics.windowMinimumWidth
    minimumHeight: LayoutMetrics.windowMinimumHeight + titleBarHeight
    title: qsTr("Tengden Launch Agent")
    color: Theme.color.surface
    frameColor: Theme.color.surface
    darkMode: StyleManager.isDarkTheme

    component WindowCaptionButton: Item {
        required property int button
        required property string glyph
        required property string accessibleName

        width: root.captionButtonWidth
        height: root.titleBarHeight
        Accessible.name: accessibleName
        Accessible.role: Accessible.Button

        readonly property bool hovered: root.hoveredCaptionButton === button
        readonly property bool pressed: root.pressedCaptionButton === button
        readonly property bool closeButton: button === NativeChromeWindow.CloseButton

        Rectangle {
            anchors.fill: parent
            color: {
                if (parent.closeButton && parent.hovered)
                    return parent.pressed ? "#a71910" : "#c42b1c";
                if (parent.pressed)
                    return root.darkMode ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.12);
                if (parent.hovered)
                    return root.darkMode ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.08);
                return "transparent";
            }
        }

        Text {
            anchors.centerIn: parent
            text: parent.glyph
            color: parent.closeButton && parent.hovered ? "white" : Theme.color.onSurfaceColor
            font.family: root.captionIconFont
            font.pixelSize: 10
            renderType: Text.NativeRendering
        }
    }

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

    function updateTopBarTooltip(target, text, active) {
        if (active) {
            topBarTooltipCloseDelay.stop();
            topBarTooltipTarget = target;
            topBarTooltipText = text;
            if (topBarTooltip.visible) {
                topBarTooltipDelay.stop();
                topBarTooltip.open();
            } else {
                topBarTooltipDelay.restart();
            }
        } else if (topBarTooltipTarget === target) {
            topBarTooltipDelay.stop();
            topBarTooltipCloseDelay.restart();
        }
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
        property string seedColor: "#0061a4"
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

    Rectangle {
        id: nativeTitleBar
        z: 110
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: root.titleBarHeight
        color: Theme.color.surface

        Image {
            anchors.left: parent.left
            anchors.leftMargin: Math.max(8, (nativeTitleBar.height - width) / 2)
            anchors.verticalCenter: parent.verticalCenter
            width: 16
            height: 16
            source: "qrc:/launch_agent/agent.ico"
            fillMode: Image.PreserveAspectFit
            mipmap: true
        }

        Text {
            anchors.left: parent.left
            anchors.leftMargin: nativeTitleBar.height
            anchors.right: captionButtons.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            elide: Text.ElideRight
            color: Theme.color.onSurfaceColor
            font.family: Theme.typography.labelSmall.family
            font.pixelSize: 12
        }

        Row {
            id: captionButtons
            anchors.top: parent.top
            anchors.right: parent.right
            height: parent.height
            spacing: 0

            WindowCaptionButton {
                button: NativeChromeWindow.MinimizeButton
                glyph: "\uE921"
                accessibleName: qsTr("Minimize")
            }

            WindowCaptionButton {
                button: NativeChromeWindow.MaximizeButton
                glyph: root.maximized ? "\uE923" : "\uE922"
                accessibleName: root.maximized ? qsTr("Restore") : qsTr("Maximize")
            }

            WindowCaptionButton {
                button: NativeChromeWindow.CloseButton
                glyph: "\uE8BB"
                accessibleName: qsTr("Close")
            }
        }
    }

    Item {
        id: appBar
        z: 100
        anchors.top: nativeTitleBar.bottom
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
                onHoveredChanged: root.updateTopBarTooltip(languageButton, languageButton.Accessible.name, hovered || focused)
                onFocusedChanged: root.updateTopBarTooltip(languageButton, languageButton.Accessible.name, hovered || focused)
                onClicked: languageDialog.open()
            }

            IconButton {
                id: themeColorButton
                objectName: "themeColorButton"
                icon: "palette"
                type: "standard"
                Accessible.name: qsTr("Choose theme color")
                onHoveredChanged: root.updateTopBarTooltip(themeColorButton, themeColorButton.Accessible.name, hovered || focused)
                onFocusedChanged: root.updateTopBarTooltip(themeColorButton, themeColorButton.Accessible.name, hovered || focused)
                onClicked: themeColorDialog.open()
            }

            IconButton {
                id: themeModeButton
                objectName: "themeModeButton"
                icon: StyleManager.isDarkTheme ? "light_mode" : "dark_mode"
                type: "standard"
                Accessible.name: StyleManager.isDarkTheme ? qsTr("Use light theme") : qsTr("Use dark theme")
                onHoveredChanged: root.updateTopBarTooltip(themeModeButton, themeModeButton.Accessible.name, hovered || focused)
                onFocusedChanged: root.updateTopBarTooltip(themeModeButton, themeModeButton.Accessible.name, hovered || focused)
                onClicked: StyleManager.isDarkTheme = !StyleManager.isDarkTheme
            }

            IconButton {
                id: logButton
                objectName: "logButton"
                icon: "folder_open"
                type: "standard"
                Accessible.name: qsTr("Open log folder")
                onHoveredChanged: root.updateTopBarTooltip(logButton, logButton.Accessible.name, hovered || focused)
                onFocusedChanged: root.updateTopBarTooltip(logButton, logButton.Accessible.name, hovered || focused)
                onClicked: AppController.openLogDirectory()
            }

            IconButton {
                id: settingsButton
                objectName: "settingsButton"
                icon: "settings"
                type: "standard"
                Accessible.name: qsTr("Agent settings")
                onHoveredChanged: root.updateTopBarTooltip(settingsButton, settingsButton.Accessible.name, hovered || focused)
                onFocusedChanged: root.updateTopBarTooltip(settingsButton, settingsButton.Accessible.name, hovered || focused)
                onClicked: settingsDialog.open()
            }

            IconButton {
                id: aboutButton
                objectName: "aboutButton"
                icon: "info"
                type: "standard"
                Accessible.name: qsTr("About Agent")
                onHoveredChanged: root.updateTopBarTooltip(aboutButton, aboutButton.Accessible.name, hovered || focused)
                onFocusedChanged: root.updateTopBarTooltip(aboutButton, aboutButton.Accessible.name, hovered || focused)
                onClicked: aboutDialog.open()
            }
        }

        Timer {
            id: topBarTooltipDelay
            interval: 500
            repeat: false
            onTriggered: {
                if (root.topBarTooltipTarget)
                    topBarTooltip.open();
            }
        }

        Timer {
            id: topBarTooltipCloseDelay
            interval: 120
            repeat: false
            onTriggered: topBarTooltip.close()
        }

        ToolTip {
            id: topBarTooltip
            text: root.topBarTooltipText
            timeout: 0
            x: {
                if (!root.topBarTooltipTarget)
                    return 0;
                const center = root.topBarTooltipTarget.mapToItem(appBar, root.topBarTooltipTarget.width / 2, 0).x;
                return Math.max(8, Math.min(appBar.width - width - 8, center - width / 2));
            }
            y: root.topBarTooltipTarget ? root.topBarTooltipTarget.mapToItem(appBar, 0, root.topBarTooltipTarget.height + 4).y : 0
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
                    font.family: Theme.typography.titleMedium.family
                    font.pixelSize: Theme.typography.titleMedium.size
                    font.weight: Theme.typography.titleMedium.weight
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
                            font.family: Theme.typography.titleMedium.family
                            font.pixelSize: Theme.typography.titleMedium.size
                            font.weight: Theme.typography.titleMedium.weight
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
                        boundsBehavior: Flickable.DragAndOvershootBounds
                        boundsMovement: Flickable.FollowBoundsBehavior

                        rebound: Transition {
                            NumberAnimation {
                                properties: "x,y"
                                duration: Motion.scrollReboundDuration
                                easing.type: Easing.BezierSpline
                                easing.bezierCurve: Motion.emphasizedDecelerate
                            }
                        }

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
                            type: "filled"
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
                            font.family: Theme.typography.bodyMedium.family
                            font.pixelSize: Theme.typography.bodyMedium.size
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
        id: settingsDialog
        objectName: "settingsDialog"
        title: qsTr("Agent settings")
        icon: "settings"
        acceptText: qsTr("Done")
        showRejectButton: false

        RowLayout {
            width: parent.width
            spacing: 16

            Rectangle {
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                radius: 16
                color: Theme.color.secondaryContainer

                Text {
                    anchors.centerIn: parent
                    text: "power_settings_new"
                    font.family: Theme.iconFont.name
                    font.pixelSize: 24
                    color: Theme.color.onSecondaryContainerColor
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    text: qsTr("Launch at startup")
                    font.family: Theme.typography.bodyLarge.family
                    font.pixelSize: Theme.typography.bodyLarge.size
                    font.weight: Theme.typography.bodyLarge.weight
                    color: Theme.color.onSurfaceColor
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Start Agent in the system tray when you sign in to Windows.")
                    font.family: Theme.typography.bodySmall.family
                    font.pixelSize: Theme.typography.bodySmall.size
                    font.weight: Theme.typography.bodySmall.weight
                    color: Theme.color.onSurfaceVariantColor
                    wrapMode: Text.Wrap
                }
            }

            Switch {
                id: launchAtStartupSwitch
                objectName: "launchAtStartupSwitch"
                checked: AppController.launchAtStartup
                onClicked: checked = AppController.setLaunchAtStartup(checked)
            }
        }
    }

    Dialog {
        id: aboutDialog
        objectName: "aboutDialog"
        title: qsTr("About")
        icon: "info"
        acceptText: qsTr("Close")
        showRejectButton: false

        ColumnLayout {
            width: parent.width
            spacing: 10

            Text {
                text: qsTr("Tengden Launch Agent")
                font.family: Theme.typography.titleLarge.family
                font.pixelSize: Theme.typography.titleLarge.size
                font.weight: Theme.typography.titleLarge.weight
                color: Theme.color.onSurfaceColor
                Layout.fillWidth: true
            }

            Text {
                text: qsTr("A desktop agent for managing software launched by Tengden Simulator Protocol.")
                font.family: Theme.typography.bodyMedium.family
                font.pixelSize: Theme.typography.bodyMedium.size
                font.weight: Theme.typography.bodyMedium.weight
                color: Theme.color.onSurfaceVariantColor
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            Text {
                text: qsTr("Version %1").arg(root.productVersion)
                font.family: Theme.typography.labelLarge.family
                font.pixelSize: Theme.typography.labelLarge.size
                font.weight: Theme.typography.labelLarge.weight
                color: Theme.color.primary
                Layout.fillWidth: true
            }

            Text {
                text: qsTr("Host ID: %1").arg(AgentModel.hostId)
                font.family: Theme.typography.bodyMedium.family
                font.pixelSize: Theme.typography.bodyMedium.size
                font.weight: Theme.typography.bodyMedium.weight
                color: Theme.color.onSurfaceColor
                Layout.fillWidth: true
            }

            Text {
                text: qsTr("Protocol server: %1").arg(AgentModel.serverAddress)
                font.family: Theme.typography.bodyMedium.family
                font.pixelSize: Theme.typography.bodyMedium.size
                font.weight: Theme.typography.bodyMedium.weight
                color: Theme.color.onSurfaceColor
                Layout.fillWidth: true
            }

            Text {
                text: qsTr("Interface fonts: Roboto (Latin) and HarmonyOS Sans SC (Chinese).\nRoboto is licensed under the SIL Open Font License 1.1. HarmonyOS Sans is distributed under its accompanying font license. License files are included with the application.")
                font.family: Theme.typography.labelSmall.family
                font.pixelSize: Theme.typography.labelSmall.size
                font.weight: Theme.typography.labelSmall.weight
                color: Theme.color.onSurfaceVariantColor
                opacity: 0.72
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                Layout.topMargin: 8
            }
        }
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
