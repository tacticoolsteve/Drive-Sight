import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 1480
    height: 920
    minimumWidth: 1120
    minimumHeight: 720
    visible: true
    title: "Drive-Sight"
    color: "#0b0e12"
    font.family: "Segoe UI"
    font.pixelSize: 13

    palette.window: "#0b0e12"
    palette.windowText: "#e8eef5"
    palette.base: "#0e141b"
    palette.alternateBase: "#111923"
    palette.text: "#e8eef5"
    palette.button: "#16212c"
    palette.buttonText: "#e8eef5"
    palette.highlight: "#2f9bff"
    palette.highlightedText: "#ffffff"
    palette.mid: "#263648"
    palette.dark: "#070b10"
    palette.midlight: "#1c2937"
    palette.light: "#e8eef5"

    property color cBg: "#0b0e12"
    property color cSidebar: "#0c1016"
    property color cPanel: "#111820"
    property color cPanelAlt: "#0d141b"
    property color cBorder: "#1e2a37"
    property color cBorderSoft: "#17222d"
    property color cText: "#e8eef5"
    property color cMuted: "#8696a8"
    property color cFaint: "#5e7186"
    property color cAccent: "#2f9bff"
    property color cAccentSoft: "#184a78"
    property color cSuccess: "#42d392"
    property color cWarn: "#f5b455"
    property color cDanger: "#ff6b75"
    property int pendingMode: -1
    Timer { id: centerNotice; interval: 1800 }
    property int currentPage: 0
    onCurrentPageChanged: if (currentPage !== 9 && hotkeys.recording >= 0) hotkeys.record(-1)
    property var navModel: [
        { title: "Dashboard" },
        { title: "Head Tracking" },
        { title: "Eye Tracking" },
        { title: "Calibration" },
        { title: "Response Curves" },
        { title: "Game Setup" },
        { title: "Camera" },
        { title: "Settings" },
        { title: "Diagnostics" }, { title: "Hotkeys" }

    ]

    component Panel: Rectangle {
        color: window.cPanel
        border.color: window.cBorder
        border.width: 1
        radius: 6
    }

    component DsButton: Button {
        id: btn
        property bool primary: false
        property bool dangerStyle: false
        implicitHeight: 34
        leftPadding: 14
        rightPadding: 14
        font.pixelSize: 11
        font.bold: true
        font.letterSpacing: 0.7
        background: Rectangle {
            radius: 4
            color: btn.down
                   ? "#175a9c"
                   : (btn.dangerStyle ? "#3a1b21" : (btn.primary ? "#1d6fbc" : "#16212c"))
            border.color: btn.dangerStyle ? "#964553" : (btn.primary ? "#46a8ff" : "#2b3d50")
            border.width: 1
            opacity: btn.enabled ? 1.0 : 0.45
        }
        contentItem: Text {
            text: btn.text
            color: btn.enabled ? "#f2f7fc" : "#718397"
            font: btn.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component DsCombo: ComboBox {
        id: combo
        property var optionModel: []
        implicitHeight: 34
        font.pixelSize: 12
        model: combo.optionModel
        background: Rectangle {
            radius: 4
            color: combo.enabled ? "#131c26" : "#10161d"
            border.color: combo.hovered || combo.popup.visible ? "#355b82" : "#263648"
            border.width: 1
        }
        contentItem: Text {
            leftPadding: 10
            rightPadding: 26
            text: combo.displayText
            color: combo.enabled ? "#dce7f2" : "#67788b"
            font: combo.font
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: Text {
            x: combo.width - width - 10
            y: combo.topPadding + (combo.availableHeight - height) / 2
            text: "▾"
            color: combo.enabled ? "#8fa3b8" : "#54677b"
            font.pixelSize: 12
        }
    }

    component DsSlider: ColumnLayout {
        id: sliderRoot
        property string label: ""
        property string unit: ""
        property real from: 0
        property real to: 1
        property real stepSize: 0.01
        property real currentValue: 0
        property int decimals: 2
        signal valueEdited(real newValue)
        spacing: 2
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text {
                text: sliderRoot.label
                color: "#c3d0de"
                font.pixelSize: 12
            }
            Item { Layout.fillWidth: true }
            Text {
                text: sliderRoot.currentValue.toFixed(sliderRoot.decimals) + sliderRoot.unit
                color: "#e8eef5"
                font.pixelSize: 12
                font.family: "monospace"
            }
        }
        Slider {
            id: sliderControl
            Layout.fillWidth: true
            implicitHeight: 24
            from: sliderRoot.from
            to: sliderRoot.to
            stepSize: sliderRoot.stepSize
            value: sliderRoot.currentValue
            onMoved: sliderRoot.valueEdited(value)
            background: Rectangle {
                x: sliderControl.leftPadding
                y: sliderControl.topPadding + sliderControl.availableHeight / 2 - height / 2
                width: sliderControl.availableWidth
                height: 4
                radius: 2
                color: "#1d2a38"
                Rectangle {
                    width: parent.width * sliderControl.visualPosition
                    height: parent.height
                    radius: 2
                    color: "#2f9bff"
                }
            }
            handle: Rectangle {
                x: sliderControl.leftPadding + sliderControl.visualPosition * (sliderControl.availableWidth - width)
                y: sliderControl.topPadding + (sliderControl.availableHeight - height) / 2
                implicitWidth: 14
                implicitHeight: 14
                radius: 7
                color: sliderControl.pressed ? "#8ac8ff" : "#e8eef5"
                border.color: "#2f9bff"
                border.width: 1
            }
        }
    }

    component DsCheck: Item {
        id: checkRoot
        property string label: ""
        property bool checked: false
        signal toggledByUser(bool newValue)
        implicitWidth: 240
        implicitHeight: 28
        RowLayout {
            anchors.fill: parent
            spacing: 9
            Rectangle {
                width: 15
                height: 15
                radius: 3
                color: checkRoot.checked ? "#2f9bff" : "#131c26"
                border.color: checkRoot.checked ? "#56b3ff" : "#364b60"
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    visible: checkRoot.checked
                    text: "✓"
                    color: "#ffffff"
                    font.pixelSize: 10
                    font.bold: true
                }
            }
            Text {
                text: checkRoot.label
                color: "#c6d3e1"
                font.pixelSize: 12
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: checkRoot.toggledByUser(!checkRoot.checked)
        }
    }

    component MetricBlock: ColumnLayout {
        id: metric
        property string label: ""
        property string value: "—"
        property string unit: ""
        spacing: 3
        Layout.fillWidth: true
        Text {
            text: metric.label
            color: "#73869a"
            font.pixelSize: 10
            font.letterSpacing: 0.9
        }
        RowLayout {
            spacing: 4
            Text {
                text: metric.value
                color: "#edf4fb"
                font.pixelSize: 22
                font.family: "monospace"
            }
            Text {
                text: metric.unit
                color: "#7e91a5"
                font.pixelSize: 10
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
            }
        }
    }

    component DataRow: RowLayout {
        id: dataRow
        property string label: ""
        property string value: ""
        property color valueColor: "#e8eef5"
        property real labelWidth: 185
        Layout.fillWidth: true
        spacing: 12
        Text {
            text: dataRow.label
            color: "#8093a8"
            font.pixelSize: 12
            Layout.preferredWidth: dataRow.labelWidth
        }
        Text {
            text: dataRow.value
            color: dataRow.valueColor
            font.pixelSize: 12
            font.family: "monospace"
            Layout.fillWidth: true
            wrapMode: Text.WrapAnywhere
        }
    }

    component AxisReadout: ColumnLayout {
        id: axisRoot
        property string label: ""
        property real value: 0
        property string unit: "°"
        property real range: 75
        property int decimals: 1
        spacing: 4
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: axisRoot.label
                color: "#8193a7"
                font.pixelSize: 10
                font.letterSpacing: 0.9
            }
            Item { Layout.fillWidth: true }
            Text {
                text: axisRoot.value.toFixed(axisRoot.decimals) + axisRoot.unit
                color: "#e8eef5"
                font.pixelSize: 13
                font.family: "monospace"
            }
        }
        Rectangle {
            id: axisTrack
            Layout.fillWidth: true
            height: 4
            radius: 2
            color: "#1a2633"
            property real normalized: Math.max(-1, Math.min(1, axisRoot.value / axisRoot.range))
            Rectangle {
                width: Math.abs(axisTrack.normalized) * axisTrack.width * 0.5
                height: parent.height
                radius: 2
                color: axisTrack.normalized >= 0 ? "#2f9bff" : "#f5b455"
                x: axisTrack.width * 0.5 + (axisTrack.normalized >= 0 ? 0 : -width)
            }
            Rectangle {
                x: axisTrack.width * 0.5 - 0.5
                width: 1
                height: 8
                y: -2
                color: "#43566a"
            }
        }
    }

    component PoseCompareRow: RowLayout {
        id: compareRow
        property string label: ""
        property real raw: 0
        property real output: 0
        property string unit: "°"
        Layout.fillWidth: true
        spacing: 10
        Text {
            text: compareRow.label
            color: "#8395a9"
            font.pixelSize: 11
            font.letterSpacing: 0.8
            Layout.preferredWidth: 58
        }
        Text {
            text: compareRow.raw.toFixed(2) + compareRow.unit
            color: "#93a6bb"
            font.pixelSize: 12
            font.family: "monospace"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
        }
        Text {
            text: compareRow.output.toFixed(2) + compareRow.unit
            color: "#e8eef5"
            font.pixelSize: 12
            font.family: "monospace"
            Layout.preferredWidth: 90
            horizontalAlignment: Text.AlignRight
        }
    }

    function clampValue(value, low, high) {
        return Math.max(low, Math.min(high, value));
    }

    function paintHead(canvas) {
        var ctx = canvas.getContext("2d");
        var w = canvas.width;
        var h = canvas.height;
        if (w <= 0 || h <= 0) {
            return;
        }
        ctx.clearRect(0, 0, w, h);
        var cx = w * 0.5;
        var cy = h * 0.5 + 2;
        var scale = Math.min(w, h) * 0.27;

        ctx.lineWidth = 1;
        ctx.strokeStyle = "#1b2938";
        ctx.beginPath();
        ctx.arc(cx, cy, scale * 1.58, 0, Math.PI * 2);
        ctx.stroke();
        ctx.beginPath();
        ctx.moveTo(cx - scale * 1.95, cy);
        ctx.lineTo(cx + scale * 1.95, cy);
        ctx.stroke();
        ctx.globalAlpha = 0.45;
        ctx.beginPath();
        ctx.moveTo(cx, cy - scale * 1.75);
        ctx.lineTo(cx, cy + scale * 1.75);
        ctx.stroke();
        ctx.globalAlpha = 1.0;

        var yaw = app.yawDeg * Math.PI / 180;
        var pitch = app.pitchDeg * Math.PI / 180;
        var roll = app.rollDeg * Math.PI / 180;
        var cyaw = Math.cos(yaw), syaw = Math.sin(yaw);
        var cpitch = Math.cos(pitch), spitch = Math.sin(pitch);
        var croll = Math.cos(roll), sroll = Math.sin(roll);

        function rotate(x, y, z) {
            var x1 = x * cyaw + z * syaw;
            var z1 = -x * syaw + z * cyaw;
            var y1 = y;
            var y2 = y1 * cpitch + z1 * spitch;
            var z2 = -y1 * spitch + z1 * cpitch;
            var x2 = x1;
            var x3 = x2 * croll + y2 * sroll;
            var y3 = -x2 * sroll + y2 * croll;
            return [x3, y3, z2];
        }

        function project(x, y, z) {
            var rotated = rotate(x, y, z);
            var perspective = 3.2 / (3.2 - rotated[2]);
            return [cx + rotated[0] * scale * perspective, cy - rotated[1] * scale * perspective];
        }

        function strokePath(points, color, width, alpha) {
            if (points.length < 2) {
                return;
            }
            ctx.beginPath();
            var first = project(points[0][0], points[0][1], points[0][2]);
            ctx.moveTo(first[0], first[1]);
            for (var i = 1; i < points.length; ++i) {
                var point = project(points[i][0], points[i][1], points[i][2]);
                ctx.lineTo(point[0], point[1]);
            }
            ctx.globalAlpha = alpha;
            ctx.strokeStyle = color;
            ctx.lineWidth = width;
            ctx.stroke();
            ctx.globalAlpha = 1.0;
        }

        // Head ellipsoid wireframe: latitude rings and longitude arcs.
        for (var lat = -60; lat <= 60; lat += 30) {
            var ring = [];
            var latRad = lat * Math.PI / 180;
            for (var lon = 0; lon <= 360; lon += 15) {
                var lonRad = lon * Math.PI / 180;
                ring.push([0.82 * Math.cos(latRad) * Math.cos(lonRad),
                           1.04 * Math.sin(latRad),
                           0.90 * Math.cos(latRad) * Math.sin(lonRad)]);
            }
            strokePath(ring, "#4f86b8", 1.1, 0.62);
        }
        for (var meridian = 0; meridian < 8; ++meridian) {
            var arc = [];
            var mRad = meridian * Math.PI / 4;
            for (var a = -75; a <= 75; a += 15) {
                var aRad = a * Math.PI / 180;
                arc.push([0.82 * Math.cos(aRad) * Math.cos(mRad),
                          1.04 * Math.sin(aRad),
                          0.90 * Math.cos(aRad) * Math.sin(mRad)]);
            }
            strokePath(arc, "#3b6e9c", 1.0, 0.5);
        }

        // Facial feature markers show orientation clearly.
        var noseBase = project(0, 0.05, 0.86);
        var noseTip = project(0, -0.08, 1.16);
        ctx.beginPath();
        ctx.moveTo(noseBase[0], noseBase[1]);
        ctx.lineTo(noseTip[0], noseTip[1]);
        ctx.strokeStyle = "#2f9bff";
        ctx.lineWidth = 2.2;
        ctx.stroke();
        ctx.beginPath();
        ctx.arc(noseTip[0], noseTip[1], 3.2, 0, Math.PI * 2);
        ctx.fillStyle = "#54b3ff";
        ctx.fill();

        var eyePoints = [project(-0.29, 0.16, 0.82), project(0.29, 0.16, 0.82)];
        for (var e = 0; e < eyePoints.length; ++e) {
            ctx.beginPath();
            ctx.arc(eyePoints[e][0], eyePoints[e][1], 3.2, 0, Math.PI * 2);
            ctx.fillStyle = "#42d392";
            ctx.fill();
        }
        strokePath([[-0.27, -0.44, 0.78], [0.0, -0.48, 0.87], [0.27, -0.44, 0.78]],
                   "#9ab1c7", 1.2, 0.8);

        // Body axes, drawn from the head origin.
        var origin = project(0, 0, 0);
        function axisLine(x, y, z, color) {
            var tip = project(x, y, z);
            ctx.beginPath();
            ctx.moveTo(origin[0], origin[1]);
            ctx.lineTo(tip[0], tip[1]);
            ctx.strokeStyle = color;
            ctx.lineWidth = 1.2;
            ctx.stroke();
        }
        axisLine(1.55, 0, 0, "#8ca0b5");
        axisLine(0, 1.5, 0, "#42d392");
        axisLine(0, 0, 1.5, "#2f9bff");

        ctx.font = "10px monospace";
        ctx.textAlign = "center";
        ctx.fillStyle = app.faceFound ? "#7e93a9" : "#65788d";
        ctx.fillText(!app.tracking ? "TRACKING STOPPED"
                     : (app.faceFound ? (app.headCalibrated ? "TRACKING" : "NEUTRAL NOT SET")
                                      : "SEARCHING FOR FACE"),
                     cx, h - 8);
    }

    Connections {
        target: app
        function onSnapshotChanged() {
            headCanvas.requestPaint();
        }
        property bool wasPending: false
        function onStateChanged() {
            if (wasPending && !app.recenterPending && app.tracking && app.calibrationMessage === "Tracking centered.") centerNotice.restart()
            wasPending = app.recenterPending
            headCanvas.requestPaint();
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // -----------------------------------------------------------------
        // Sidebar
        // -----------------------------------------------------------------
        Rectangle {
            Layout.preferredWidth: 206
            Layout.fillHeight: true
            color: window.cSidebar
            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: "#17212b"
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.bottomMargin: 16
                    spacing: 10
                    Rectangle {
                        width: 4
                        height: 38
                        radius: 2
                        color: window.cAccent
                    }
                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "DRIVE-SIGHT"
                            color: "#f1f6fb"
                            font.pixelSize: 17
                            font.bold: true
                            font.letterSpacing: 1.6
                        }

                    }
                }

                Repeater {
                    model: window.navModel
                    delegate: Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 42
                        radius: 4
                        color: window.currentPage === index
                               ? "#16283b"
                               : (navMouse.containsMouse ? "#121b25" : "transparent")
                        Rectangle {
                            visible: window.currentPage === index
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            width: 3
                            height: 20
                            radius: 1.5
                            color: window.cAccent
                        }
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 13
                            anchors.rightMargin: 10
                            spacing: 11
                            Text {
                                text: modelData.title
                                color: window.currentPage === index ? "#eef5fc" : "#a9b8c9"
                                font.pixelSize: 13
                                font.weight: window.currentPage === index ? Font.DemiBold : Font.Normal
                                Layout.fillWidth: true
                            }
                        }
                        MouseArea {
                            id: navMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: window.currentPage = index
                        }
                    }
                }

                Item { Layout.fillHeight: true }
                DsButton { Layout.fillWidth: true; visible: app.tracking; text: app.paused ? "Resume output" : "Pause output"; onClicked: app.shortcut(1) }
                DsButton { Layout.fillWidth: true; visible: updates.notes.length > 0; text: "Release notes"; onClicked: releaseNotes.open() }
                DsButton { Layout.fillWidth: true; visible: updates.message.length > 0 && updates.stage !== 1; text: "Manual download"; onClicked: updates.manual() }
                Text {
                    Layout.fillWidth: true
                    text: updates.message
                    maximumLineCount: 4
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    visible: text.length > 0
                    wrapMode: Text.WordWrap
                    color: "#9fb7ce"
                    font.pixelSize: 12
                }
                DsButton {
                    Layout.fillWidth: true
                    text: ["Check for updates", "Please wait…", "Download update", "Install and exit"][updates.stage]
                    enabled: updates.stage !== 1 && !(updates.stage === 3 && app.tracking)
                    primary: updates.stage >= 2
                    onClicked: updates.advance()
                }
                Text {
                    visible: updates.stage === 3 && app.tracking
                    text: "Stop tracking to install."
                    color: window.cWarn
                }
            }
        }

        // -----------------------------------------------------------------
        // Main area
        // -----------------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 60
                color: "#0c1016"
                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 1
                    color: "#1a2531"
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22
                    anchors.rightMargin: 22
                    spacing: 12
                    Text {
                        text: window.navModel[window.currentPage].title
                        color: "#f0f5fb"
                        font.pixelSize: 19
                        font.weight: Font.DemiBold
                    }
                    Item { Layout.fillWidth: true }
                    Rectangle {
                        implicitHeight: 36
                        implicitWidth: modeStrip.implicitWidth + 6
                        color: "#111d2a"
                        radius: 7
                        Row {
                            id: modeStrip
                            anchors.centerIn: parent
                            spacing: 2
                            Repeater {
                                model: ["Head", "Eyes", "Both"]
                                Button {
                                    width: 68; height: 30
                                    id: modeButton
                                    property bool selectedMode: app.eyeMode === index
                                    background: Rectangle {
                                        radius: 5
                                        color: modeButton.selectedMode ? "#205f99" : modeButton.hovered ? "#1c3249" : "transparent"
                                    }
                                    contentItem: Text {
                                        text: modelData
                                        color: modeButton.selectedMode ? "white" : "#b6c9de"
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                        font.weight: Font.DemiBold
                                    }
                                    ToolTip.visible: hovered
                                    ToolTip.text: index && app.eyeStep < 5 ? "Calibrate eyes first" : "Use " + modelData.toLowerCase()
                                    onClicked: {
                                        if (index && app.eyeStep < 5) {
                                            window.pendingMode = index
                                            window.currentPage = 2
                                        } else {
                                            window.pendingMode = -1
                                            app.changeEyeMode(index)
                                        }
                                    }
                                }
                            }
                        }
                    }
                    DsButton {
                        text: app.recenterPending ? "Hold still" : centerNotice.running ? "Centered" : "Recenter"
                        enabled: app.tracking && !app.recenterPending
                        onClicked: app.recenter()
                    }
                    Rectangle {
                        implicitWidth: statusRow.implicitWidth + 20
                        implicitHeight: 26
                        radius: 13
                        color: "#121b24"
                        border.color: "#223244"
                        border.width: 1
                        RowLayout {
                            id: statusRow
                            anchors.centerIn: parent
                            spacing: 7
                            Rectangle {
                                width: 7
                                height: 7
                                radius: 3.5
                                color: app.tracking
                                       ? (app.cameraConnected ? (app.faceFound ? window.cSuccess : window.cWarn)
                                                              : window.cDanger)
                                       : "#5d7084"
                            }
                            Text {
                                text: app.recenterPending ? "Waiting for tracking" : app.paused ? "Output paused" : app.status
                                color: "#c8d5e3"
                                font.pixelSize: 11
                                font.letterSpacing: 0.3
                            }
                        }
                    }
                    Text {
                        text: "v" + app.version
                        color: "#566a7f"
                        font.pixelSize: 11
                        font.family: "monospace"
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: window.currentPage

                // =========================================================
                // 01 Dashboard
                // =========================================================
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 14

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumWidth: 560
                                Layout.preferredWidth: 860
                                spacing: 14

                                Panel {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: 340
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 10
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 9
                                            Rectangle {
                                                width: 6
                                                height: 6
                                                radius: 3
                                                color: app.hasPreview ? window.cSuccess : "#5a6d81"
                                            }
                                            Text {
                                                text: "LIVE CAMERA"
                                                color: "#a9b9ca"
                                                font.pixelSize: 11
                                                font.bold: true
                                                font.letterSpacing: 1.1
                                            }
                                            Text {
                                                text: app.hasPreview ? "ACTIVE" : "RELEASED"
                                                color: app.hasPreview ? "#6dcba4" : "#65798d"
                                                font.pixelSize: 10
                                                font.letterSpacing: 0.9
                                            }
                                            Item { Layout.fillWidth: true }
                                            Text {
                                                visible: app.tracking
                                                text: app.cameras.length > 0 && app.cameraSelection >= 0
                                                      ? app.cameras[app.cameraSelection] : "Camera"
                                                color: "#8094a9"
                                                font.pixelSize: 11
                                                elide: Text.ElideRight
                                                Layout.maximumWidth: 230
                                            }
                                            DsCombo {
                                                Layout.preferredWidth: 220
                                                visible: !app.tracking
                                                enabled: app.cameras.length > 0
                                                optionModel: app.cameras.length > 0 ? app.cameras : ["No camera detected"]
                                                currentIndex: app.cameras.length > 0 ? app.cameraSelection : 0
                                                onActivated: app.cameraSelection = currentIndex
                                            }
                                            DsButton {
                                                text: app.tracking ? "STOP TRACKING" : "START TRACKING"
                                                primary: !app.tracking
                                                dangerStyle: app.tracking
                                                onClicked: app.tracking ? app.stopTracking() : app.startTracking()
                                            }
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            color: "#06090c"
                                            border.color: "#1c2835"
                                            border.width: 1
                                            radius: 4
                                            clip: true

                                            Image {
                                                anchors.fill: parent
                                                anchors.margins: 2
                                                fillMode: Image.PreserveAspectFit
                                                asynchronous: true
                                                cache: false
                                                retainWhileLoading: true
                                                source: app.hasPreview ? "image://frame/" + app.previewRevision : ""
                                                visible: app.hasPreview
                                            }

                                            ColumnLayout {
                                                anchors.centerIn: parent
                                                visible: !app.hasPreview
                                                spacing: 9
                                                width: Math.min(parent.width - 60, 560)
                                                Text {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    text: app.tracking ? app.status : "Camera capture is stopped"
                                                    color: "#c6d4e3"
                                                    font.pixelSize: 16
                                                    font.weight: Font.DemiBold
                                                }
                                                Text {
                                                    Layout.fillWidth: true
                                                    text: app.lastError.length > 0
                                                          ? app.lastError
                                                          : (app.tracking
                                                             ? "Waiting for the first processed frame."
                                                             : "Choose a webcam above, then select Start tracking.")
                                                    color: app.lastError.length > 0 ? window.cWarn : "#74889d"
                                                    font.pixelSize: 12
                                                    wrapMode: Text.WordWrap
                                                    horizontalAlignment: Text.AlignHCenter
                                                }
                                                Text {
                                                    visible: app.lastError.length > 0 && !app.tracking
                                                    Layout.alignment: Qt.AlignHCenter
                                                    text: "Open the Camera page to refresh devices."
                                                    color: "#61768c"
                                                    font.pixelSize: 11
                                                }
                                            }

                                            Rectangle {
                                                visible: app.hasPreview
                                                anchors.left: parent.left
                                                anchors.top: parent.top
                                                anchors.margins: 10
                                                width: liveRow.implicitWidth + 16
                                                height: 23
                                                radius: 3
                                                color: "#cc090d12"
                                                border.color: "#263748"
                                                border.width: 1
                                                RowLayout {
                                                    id: liveRow
                                                    anchors.centerIn: parent
                                                    spacing: 6
                                                    Rectangle {
                                                        width: 6
                                                        height: 6
                                                        radius: 3
                                                        color: window.cSuccess
                                                    }
                                                    Text {
                                                        text: "LIVE / " + (app.mirrorPreview ? "MIRRORED" : "UNMIRRORED")
                                                        color: "#b9c9da"
                                                        font.pixelSize: 9
                                                        font.letterSpacing: 0.8
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                Panel {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 100
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 15
                                        spacing: 14

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 110
                                            Layout.maximumWidth: 180
                                            spacing: 3
                                            Text {
                                                text: "TRACKING CONFIDENCE"
                                                color: "#73869a"
                                                font.pixelSize: 10
                                                font.letterSpacing: 0.9
                                            }
                                            Text {
                                                text: app.faceFound
                                                      ? Math.round(app.confidence * 100) + "%"
                                                      : "—"
                                                color: "#edf4fb"
                                                font.pixelSize: 22
                                                font.family: "monospace"
                                            }
                                            Rectangle {
                                                Layout.fillWidth: true
                                                height: 3
                                                radius: 1.5
                                                color: "#1a2836"
                                                Rectangle {
                                                    width: parent.width * window.clampValue(app.confidence, 0, 1)
                                                    height: parent.height
                                                    radius: 1.5
                                                    color: app.confidence > 0.6 ? window.cAccent
                                                           : (app.confidence > 0.3 ? window.cWarn : window.cDanger)
                                                }
                                            }
                                        }
                                        Rectangle { width: 1; Layout.fillHeight: true; color: "#1d2a37" }
                                        MetricBlock { label: "CAPTURE FPS"; value: app.captureFps.toFixed(1); unit: "fps" }
                                        Rectangle { width: 1; Layout.fillHeight: true; color: "#1d2a37" }
                                        MetricBlock { label: "PROCESS FPS"; value: app.processingFps.toFixed(1); unit: "fps" }
                                        Rectangle { width: 1; Layout.fillHeight: true; color: "#1d2a37" }
                                        MetricBlock { label: "LATENCY"; value: app.latencyMs.toFixed(1); unit: "ms" }
                                        Rectangle { width: 1; Layout.fillHeight: true; color: "#1d2a37" }
                                        MetricBlock { label: "INFERENCE"; value: app.inferenceMs.toFixed(1); unit: "ms" }
                                        Rectangle { width: 1; Layout.fillHeight: true; color: "#1d2a37" }
                                        MetricBlock { label: "DROPPED"; value: app.droppedFrames.toFixed(0); unit: "frames" }
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.preferredWidth: 350
                                Layout.maximumWidth: 350
                                Layout.minimumWidth: 350
                                Layout.fillHeight: true
                                spacing: 14

                                Panel {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 310
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 6
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                text: "HEAD ORIENTATION"
                                                color: "#a9b9ca"
                                                font.pixelSize: 11
                                                font.bold: true
                                                font.letterSpacing: 1.1
                                            }
                                            Item { Layout.fillWidth: true }
                                            Text {
                                                text: app.faceFound ? "FACE LOCKED" : "NO FACE"
                                                color: app.faceFound ? "#6dcba4" : "#6b7e92"
                                                font.pixelSize: 10
                                                font.letterSpacing: 0.8
                                            }
                                        }
                                        Canvas {
                                            id: headCanvas
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            antialiasing: true
                                            renderStrategy: Canvas.Cooperative
                                            onPaint: window.paintHead(headCanvas)
                                            onWidthChanged: requestPaint()
                                            onHeightChanged: requestPaint()
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 10
                                            Text { text: "YAW " + app.yawDeg.toFixed(1) + "°"; color: "#c5d3e2"; font.pixelSize: 11; font.family: "monospace"; Layout.fillWidth: true }
                                            Text { text: "PITCH " + app.pitchDeg.toFixed(1) + "°"; color: "#c5d3e2"; font.pixelSize: 11; font.family: "monospace"; Layout.fillWidth: true }
                                            Text { text: "ROLL " + app.rollDeg.toFixed(1) + "°"; color: "#c5d3e2"; font.pixelSize: 11; font.family: "monospace"; Layout.fillWidth: true }
                                        }
                                    }
                                }

                                Panel {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 9
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                text: "SIX-AXIS OUTPUT"
                                                color: "#a9b9ca"
                                                font.pixelSize: 11
                                                font.bold: true
                                                font.letterSpacing: 1.1
                                            }
                                            Item { Layout.fillWidth: true }
                                            Text {
                                                text: app.headCalibrated ? "CALIBRATED" : "UNCALIBRATED"
                                                color: app.headCalibrated ? "#6dcba4" : window.cWarn
                                                font.pixelSize: 10
                                                font.letterSpacing: 0.8
                                            }
                                        }
                                        AxisReadout { label: "YAW"; value: app.yawDeg; range: 75 }
                                        AxisReadout { label: "PITCH"; value: app.pitchDeg; range: 60 }
                                        AxisReadout { label: "ROLL"; value: app.rollDeg; range: 45 }
                                        AxisReadout { label: "X / SURGE"; value: app.xMm; unit: " mm"; range: 80; decimals: 1 }
                                        AxisReadout { label: "Y / SWAY"; value: app.yMm; unit: " mm"; range: 60; decimals: 1 }
                                        AxisReadout { label: "Z / FORWARD"; value: app.zMm; unit: " mm"; range: 100; decimals: 1 }
                                    }
                                }

                                Panel {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 92
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 14
                                        spacing: 5
                                        DataRow { label: "TRACKING MODE"; value: ["Head only (6-DoF)", "Eyes only", "Head + eyes"][app.eyeMode]; valueColor: "#cfe0f1" }
                                        DataRow { label: "GAME PROFILE"; value: app.profile; valueColor: "#8296ab" }
                                        DataRow {
                                            label: "GAME OUTPUT"
                                            value: app.outputMode === "Off" ? "Off  •  Open Game Setup" : app.bridgeMessage
                                            valueColor: app.outputMode === "Off" ? "#7e91a5" : "#67b8ff"
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // =========================================================
                // 02 Head Tracking
                // =========================================================
                Item {
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        Panel {
                            Layout.preferredWidth: 480
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 9
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "RESPONSE SHAPING"
                                        color: "#a9b9ca"
                                        font.pixelSize: 11
                                        font.bold: true
                                        font.letterSpacing: 1.1
                                    }
                                    Item { Layout.fillWidth: true }
                                    DsButton {
                                        text: "RESET DEFAULTS"
                                        implicitHeight: 28
                                        font.pixelSize: 10
                                        onClicked: app.resetHeadSettings()
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Changes apply to the live tracking engine immediately."
                                    color: "#72869b"
                                    font.pixelSize: 11
                                    Layout.bottomMargin: 2
                                }
                                DsSlider {
                                    label: "SMOOTHING"
                                    currentValue: app.smoothing
                                    from: 0
                                    to: 1
                                    stepSize: 0.01
                                    decimals: 2
                                    Layout.fillWidth: true
                                    onValueEdited: function(value) { app.smoothing = value }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 3; Layout.bottomMargin: 3 }
                                Text {
                                    text: "ROTATION SENSITIVITY"
                                    color: "#6f8499"
                                    font.pixelSize: 10
                                    font.letterSpacing: 0.9
                                }
                                DsSlider {
                                    label: "YAW SENSITIVITY"
                                    unit: "x"
                                    currentValue: app.yawSensitivity
                                    from: 0.2; to: 3.0; stepSize: 0.05; decimals: 2
                                    Layout.fillWidth: true
                                    onValueEdited: function(value) { app.yawSensitivity = value }
                                }
                                DsSlider {
                                    label: "PITCH SENSITIVITY"
                                    unit: "x"
                                    currentValue: app.pitchSensitivity
                                    from: 0.2; to: 3.0; stepSize: 0.05; decimals: 2
                                    Layout.fillWidth: true
                                    onValueEdited: function(value) { app.pitchSensitivity = value }
                                }
                                DsSlider {
                                    label: "ROLL SENSITIVITY"
                                    unit: "x"
                                    currentValue: app.rollSensitivity
                                    from: 0.2; to: 3.0; stepSize: 0.05; decimals: 2
                                    Layout.fillWidth: true
                                    onValueEdited: function(value) { app.rollSensitivity = value }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 3; Layout.bottomMargin: 3 }
                                Text {
                                    text: "ROTATION DEADZONE"
                                    color: "#6f8499"
                                    font.pixelSize: 10
                                    font.letterSpacing: 0.9
                                }
                                DsSlider {
                                    label: "YAW DEADZONE"
                                    unit: "°"
                                    currentValue: app.yawDeadzone
                                    from: 0; to: 5; stepSize: 0.05; decimals: 2
                                    Layout.fillWidth: true
                                    onValueEdited: function(value) { app.yawDeadzone = value }
                                }
                                DsSlider {
                                    label: "PITCH DEADZONE"
                                    unit: "°"
                                    currentValue: app.pitchDeadzone
                                    from: 0; to: 5; stepSize: 0.05; decimals: 2
                                    Layout.fillWidth: true
                                    onValueEdited: function(value) { app.pitchDeadzone = value }
                                }
                                DsSlider {
                                    label: "ROLL DEADZONE"
                                    unit: "°"
                                    currentValue: app.rollDeadzone
                                    from: 0; to: 5; stepSize: 0.05; decimals: 2
                                    Layout.fillWidth: true
                                    onValueEdited: function(value) { app.rollDeadzone = value }
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }

                        Panel {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 380
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 16
                                spacing: 10
                                Text {
                                    text: "AXIS POLARITY"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 24
                                    DsCheck {
                                        Layout.fillWidth: true
                                        label: "Invert yaw"
                                        checked: app.invertYaw
                                        onToggledByUser: function(value) { app.invertYaw = value }
                                    }
                                    DsCheck {
                                        Layout.fillWidth: true
                                        label: "Invert pitch"
                                        checked: app.invertPitch
                                        onToggledByUser: function(value) { app.invertPitch = value }
                                    }
                                    DsCheck {
                                        Layout.fillWidth: true
                                        label: "Invert roll"
                                        checked: app.invertRoll
                                        onToggledByUser: function(value) { app.invertRoll = value }
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Canonical output is positive for right yaw, upward pitch, right head tilt, right translation, upward translation, and forward translation."
                                    color: "#758a9f"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 4; Layout.bottomMargin: 4 }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "LIVE POSE"
                                        color: "#a9b9ca"
                                        font.pixelSize: 11
                                        font.bold: true
                                        font.letterSpacing: 1.1
                                    }
                                    Item { Layout.fillWidth: true }
                                    Text { text: "RAW"; color: "#70849a"; font.pixelSize: 10; font.letterSpacing: 0.8; Layout.preferredWidth: 110; horizontalAlignment: Text.AlignRight }
                                    Text { text: "OUTPUT"; color: "#8fbde8"; font.pixelSize: 10; font.letterSpacing: 0.8; Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight }
                                }
                                PoseCompareRow { label: "YAW"; raw: app.rawYawDeg; output: app.yawDeg }
                                PoseCompareRow { label: "PITCH"; raw: app.rawPitchDeg; output: app.pitchDeg }
                                PoseCompareRow { label: "ROLL"; raw: app.rawRollDeg; output: app.rollDeg }
                                PoseCompareRow { label: "X"; raw: app.rawXMm; output: app.xMm; unit: " mm" }
                                PoseCompareRow { label: "Y"; raw: app.rawYMm; output: app.yMm; unit: " mm" }
                                PoseCompareRow { label: "Z"; raw: app.rawZMm; output: app.zMm; unit: " mm" }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 4; Layout.bottomMargin: 4 }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    DsButton {
                                        text: app.recenterPending ? "RECENTERING..." : "SET NEUTRAL POSITION"
                                        primary: true
                                        enabled: app.tracking && !app.recenterPending
                                        onClicked: app.recenter()
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: app.calibrationMessage.length > 0
                                              ? app.calibrationMessage
                                              : (app.headCalibrated ? "Neutral reference is active."
                                                                    : "No neutral reference stored for this session.")
                                        color: app.calibrationMessage.length > 0 ? "#9ebbd8" : "#71859a"
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Translation sensitivity, movement limits, and graphical response curves are supported by the core pipeline. Their dedicated editor and persistence controls are planned for a later step."
                                    color: "#5f7388"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }
                    }
                }

                // =========================================================
                // 03 Eye Tracking
                // =========================================================
                Item {
                    Panel {
                        anchors.fill: parent
                        anchors.margins: 18
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: Math.min(parent.width - 80, 680)
                            spacing: 12
                            Rectangle {
                                width: 34; height: 3; radius: 1.5; color: window.cAccent
                                Layout.alignment: Qt.AlignHCenter
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "EYE CALIBRATION  /  EXPERIMENTAL"
                                color: "#d9e5f1"
                                font.pixelSize: 17
                                font.bold: true
                                font.letterSpacing: 0.8
                            }
                            Text {
                                Layout.fillWidth: true
                                text: app.eyeStep === 5 ? "Choose a tracking mode in the top bar or confirm below to return to the dashboard." : "Start tracking and hold your head still. Maximize the window. Look at the center first, then at each target, then press Space without shifting your gaze. Hold until the next prompt. Stopping clears calibration."
                                color: "#8296ab"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                                horizontalAlignment: Text.AlignHCenter
                                lineHeight: 1.2
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                color: app.eyesVisible ? window.cSuccess : "#edb966"
                                text: app.eyeStep === 5 ? "Calibration complete" : !app.tracking ? "Tracking stopped" : !app.eyesVisible ? "Waiting for both eyes"
                                    : app.collectingEyes ? "Hold steady   " + app.eyeProgress + " / 12"
                                    : "Look at  " +
                                      ["CENTER", "LEFT", "RIGHT", "TOP", "BOTTOM"][app.eyeStep] + "   ·   " + (app.eyeStep + 1) + " / 5"
                                font.pixelSize: 18
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                visible: app.eyeRejected
                                text: "Unclear sample. Keep your head still and retry the displayed target."
                                color: "#edb966"
                            }
                            RowLayout {
                                Layout.alignment: Qt.AlignHCenter
                                DsButton {
                                    visible: app.eyeStep < 5
                                    text: "CAPTURE  /  SPACE"
                                    enabled: app.eyesVisible && !app.collectingEyes && app.eyeStep < 5
                                    primary: true
                                    onClicked: app.captureEyes()
                                    Shortcut {
                                        sequence: "Space"
                                        enabled: window.currentPage === 2 && app.eyesVisible && app.eyeStep < 5 && !app.collectingEyes
                                        autoRepeat: false
                                        onActivated: app.captureEyes()
                                    }
                                }
                                DsButton {
                                    visible: app.eyeStep === 5
                                    text: window.pendingMode === 1 ? "USE EYES" : "USE HEAD + EYES"
                                    primary: true
                                    onClicked: { app.changeEyeMode(window.pendingMode === 1 ? 1 : 2); window.pendingMode = -1; window.currentPage = 0 }
                                }
                                DsButton {
                                    visible: app.eyeStep === 5
                                    text: "DASHBOARD"
                                    onClicked: window.currentPage = 0
                                }
                                DsButton { text: "RESET"; enabled: app.tracking; onClicked: app.resetEyes() }
                            }
                        }
                    }
                }

                // =========================================================
                // 04 Calibration
                // =========================================================
                Item {
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        Panel {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 440
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 12
                                Text {
                                    text: "NEUTRAL HEAD CALIBRATION"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "This session calibrates the neutral head pose. Neutral capture sets the zero point for yaw, pitch, roll, and translation."
                                    color: "#8094a9"
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                }
                                Repeater {
                                    model: [
                                        { n: "01", t: "Position the camera near screen height, facing you with your whole face in view." },
                                        { n: "02", t: "Start tracking and check that the face overlay stays stable." },
                                        { n: "03", t: "Sit naturally in your driving position and look straight at the screen center." },
                                        { n: "04", t: "Press Set neutral position. Keep your head still until the status confirms." },
                                        { n: "05", t: "Check that yaw, pitch, roll, and translation read close to zero while looking forward." }
                                    ]
                                    delegate: RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 12
                                        Text {
                                            text: modelData.n
                                            color: "#67b8ff"
                                            font.pixelSize: 11
                                            font.family: "monospace"
                                            Layout.alignment: Qt.AlignTop
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.t
                                            color: "#b6c5d5"
                                            font.pixelSize: 12
                                            wrapMode: Text.WordWrap
                                        }
                                    }
                                }
                                Item { Layout.fillHeight: true }
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 1
                                    color: "#1d2a37"
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12
                                    DsButton {
                                        text: app.recenterPending ? "CAPTURING NEUTRAL..." : "SET NEUTRAL POSITION"
                                        primary: true
                                        enabled: app.tracking && !app.recenterPending
                                        onClicked: app.recenter()
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: !app.tracking
                                              ? "Start tracking from the Dashboard first."
                                              : (app.calibrationMessage.length > 0
                                                 ? app.calibrationMessage
                                                 : (app.headCalibrated
                                                    ? "Calibration saved for this session."
                                                    : "No neutral reference stored for this session."))
                                        color: app.headCalibrated ? "#7fd4af" : "#8498ad"
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }

                        Panel {
                            Layout.preferredWidth: 400
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 9
                                Text {
                                    text: "CALIBRATION CHECKS"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                DataRow {
                                    label: "TRACKING STATE"
                                    value: app.tracking ? app.status : "Stopped"
                                    valueColor: app.tracking ? "#cfe0f1" : "#7a8da1"
                                }
                                DataRow {
                                    label: "FACE VISIBLE"
                                    value: app.faceFound ? "Yes" : "No"
                                    valueColor: app.faceFound ? "#6dcba4" : window.cWarn
                                }
                                DataRow {
                                    label: "NEUTRAL REFERENCE"
                                    value: app.headCalibrated ? "Captured" : "Not set"
                                    valueColor: app.headCalibrated ? "#6dcba4" : window.cWarn
                                }
                                DataRow {
                                    label: "POSE CONFIDENCE"
                                    value: app.faceFound ? Math.round(app.confidence * 100) + "%" : "—"
                                }
                                DataRow {
                                    label: "REPROJECTION ERROR"
                                    value: app.faceFound ? app.reprojectionErrorPx.toFixed(2) + " px" : "—"
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 4; Layout.bottomMargin: 4 }
                                Text {
                                    text: "LIVE ORIENTATION"
                                    color: "#6f8499"
                                    font.pixelSize: 10
                                    font.letterSpacing: 0.9
                                }
                                DataRow { label: "YAW / PITCH / ROLL"; value: app.yawDeg.toFixed(2) + "° / " + app.pitchDeg.toFixed(2) + "° / " + app.rollDeg.toFixed(2) + "°" }
                                DataRow { label: "X / Y / Z"; value: app.xMm.toFixed(1) + " / " + app.yMm.toFixed(1) + " / " + app.zMm.toFixed(1) + " mm" }
                                Item { Layout.fillHeight: true }
                                Rectangle {
                                    Layout.fillWidth: true
                                    color: "#0d141b"
                                    border.color: "#1d2a37"
                                    radius: 4
                                    implicitHeight: eyeNote.implicitHeight + 24
                                    Text {
                                        id: eyeNote
                                        anchors.fill: parent
                                        anchors.margins: 12
                                        text: "For gaze calibration, open Eye Tracking. Capture all five targets before selecting eyes-only or combined output."
                                        color: "#6e8297"
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }
                    }
                }

                // =========================================================
                // 05 Response Curves
                // =========================================================
                Item {
                    Panel {
                        anchors.fill: parent
                        anchors.margins: 18
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: Math.min(parent.width - 80, 700)
                            spacing: 12
                            Rectangle {
                                width: 34; height: 3; radius: 1.5; color: window.cAccent
                                Layout.alignment: Qt.AlignHCenter
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "INTERACTIVE CURVE EDITOR PENDING"
                                color: "#d9e5f1"
                                font.pixelSize: 17
                                font.bold: true
                                font.letterSpacing: 0.8
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "The tracking core already evaluates monotone cubic response curves per axis, and the recentered output uses them. A graphical editor for adding, dragging, resetting, copying, and saving curves is not connected to the interface yet."
                                color: "#8296ab"
                                font.pixelSize: 13
                                wrapMode: Text.WordWrap
                                horizontalAlignment: Text.AlignHCenter
                                lineHeight: 1.2
                            }
                        }
                    }
                }

                // =========================================================
                // 06 Game Profiles
                // =========================================================
                Item {
                    Panel {
                        anchors.fill: parent
                        anchors.margins: 18
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: Math.min(parent.width - 64, 760)
                            spacing: 16
                            Text { text: "Motion presets"; color: window.cText; font.pixelSize: 21; font.bold: true }
                            Text { text: "Choose how movement feels. Presets replace head tuning and leave the game connection unchanged."; color: window.cMuted; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 12
                                Repeater {
                                    model: ["Racing", "Trucking", "Flight"]
                                    delegate: Button {
                                        id: preset
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        implicitHeight: 82
                                        property bool activePreset: app.profile === modelData
                                        background: Rectangle {
                                            radius: 8
                                            color: preset.activePreset ? "#152f4a" : preset.hovered ? "#192a3c" : "#101923"
                                            border.color: preset.activePreset ? window.cAccent : "#293d52"
                                        }
                                        contentItem: Column {
                                            spacing: 8
                                            topPadding: 8
                                            leftPadding: 10
                                            Text { text: modelData; font.pixelSize: 16; font.bold: true; color: preset.activePreset ? "#74bfff" : window.cText }
                                            Text { text: ["Fast turns  ·  45% smoothing", "Cab view  ·  65% smoothing", "Wide view  ·  55% smoothing"][index]; color: "#a1b5ca"; font.pixelSize: 11 }
                                        }
                                        onClicked: app.applyPreset(index)
                                    }
                                }
                            }
                            Text { text: "Game connection"; color: window.cText; font.pixelSize: 19; font.bold: true }
                            RowLayout {
                                Layout.fillWidth: true
                                DsCombo {
                                    Layout.preferredWidth: 235
                                    optionModel: app.outputModes
                                    currentIndex: app.outputModes.indexOf(app.outputMode)
                                    onActivated: app.outputMode = app.outputModes[currentIndex]
                                }
                                Text { text: app.outputMode === "Direct shared memory" ? "Experimental  ·  Close OpenTrack first" : app.bridgeMessage; color: window.cMuted; Layout.fillWidth: true; elide: Text.ElideRight }
                                DsButton { text: app.tracking ? "Stop" : "Start tracking"; primary: !app.tracking; onClicked: app.shortcut(0) }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 92
                                radius: 8
                                color: "#0c151e"
                                ColumnLayout {
                                    anchors.fill: parent; anchors.margins: 12
                                    DataRow { label: "CAMERA"; value: app.lastError || app.status; labelWidth: 112 }
                                    DataRow { label: "OUTPUT"; value: app.outputStatus; labelWidth: 112 }
                                    DataRow { label: "MOTION"; labelWidth: 112; value: app.profile + "   ·   " + app.sentPackets + " updates sent   ·   " + (app.recenterPending ? "Hold still" : app.headCalibrated ? "Centered" : "Recenter needed") }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "American Truck Simulator"; font.pixelSize: 16; color: window.cText; font.bold: true }
                                Item { Layout.fillWidth: true }
                                DsButton { text: guide.visible ? "Hide guide" : "Show guide"; onClicked: guide.visible = !guide.visible }
                            }
                            ColumnLayout {
                                id: guide
                                visible: false
                                Layout.fillWidth: true
                                Text {
                                    Layout.fillWidth: true; color: "#b7cbe1"; wrapMode: Text.WordWrap; lineHeight: 1.25
                                    text: app.outputMode === "Direct shared memory"
                                        ? "Leave the compatible game client installed. Close ATS and OpenTrack. Start Drive-Sight tracking, recenter, then launch ATS. If the view stays still, close ATS and switch to OpenTrack UDP. Direct mode is unverified."
                                        : "Close ATS and OpenTrack. Create the UDP profile below, then select Drive-Sight ATS 3.ini in OpenTrack and press Start. Start Drive-Sight, look forward and recenter. Check the preview before launching ATS. Use only Drive-Sight for centering."
                                }
                                DsButton { text: "Create OpenTrack profile  ·  UDP 4242"; onClicked: app.configureTruck() }
                                Text { text: app.setupMessage; visible: text.length > 0; color: "#90c8fc"; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                            }
                        }
                    }
                }
                // =========================================================
                // 07 Camera
                // =========================================================
                Item {
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        Panel {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 480
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 12
                                Text {
                                    text: "CAMERA DEVICE"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text { text: "Input"; color: "#b6c5d5"; font.pixelSize: 12; Layout.preferredWidth: 110 }
                                    DsCombo {
                                        Layout.fillWidth: true
                                        enabled: app.cameras.length > 0
                                        optionModel: app.cameras.length > 0 ? app.cameras : ["No camera detected"]
                                        currentIndex: app.cameras.length > 0 ? app.cameraSelection : 0
                                        onActivated: app.cameraSelection = currentIndex
                                    }
                                    DsButton {
                                        text: "REFRESH"
                                        onClicked: app.refreshCameras()
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text { text: "Resolution"; color: "#b6c5d5"; font.pixelSize: 12; Layout.preferredWidth: 110 }
                                    DsCombo {
                                        Layout.fillWidth: true
                                        optionModel: app.resolutionLabels
                                        currentIndex: app.resolutionIndex
                                        onActivated: app.resolutionIndex = currentIndex
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text { text: "Frame rate"; color: "#b6c5d5"; font.pixelSize: 12; Layout.preferredWidth: 110 }
                                    DsCombo {
                                        Layout.fillWidth: true
                                        optionModel: app.fpsLabels
                                        currentIndex: app.fpsIndex
                                        onActivated: app.fpsIndex = currentIndex
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835" }
                                DataRow { label: "NEGOTIATED FORMAT"; value: app.actualFormatText }
                                DataRow { label: "CAPTURE BACKEND"; value: app.cameraBackend }
                                DataRow { label: "CONNECTION"; value: app.tracking ? (app.cameraConnected ? "Connected" : "Reconnecting...") : "Released"; valueColor: app.tracking && !app.cameraConnected ? window.cWarn : "#cfddec" }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 6
                                    spacing: 10
                                    DsButton {
                                        text: app.tracking ? "STOP TRACKING" : "START TRACKING"
                                        primary: !app.tracking
                                        dangerStyle: app.tracking
                                        enabled: app.hasCamera || app.tracking
                                        onClicked: app.tracking ? app.stopTracking() : app.startTracking()
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: "Changing input, resolution, or frame rate restarts tracking and clears the current neutral calibration."
                                        color: "#677c91"
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                    }
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }

                        Panel {
                            Layout.preferredWidth: 400
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 10
                                Text {
                                    text: "CAMERA GUIDANCE"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Use a camera that supports 720p at 30 FPS. 1080p at 30 or 60 FPS is requested when selected; the negotiated format above shows what the driver actually delivered."
                                    color: "#93a7bc"
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835" }
                                Text { text: "POSITIONING CHECKLIST"; color: "#6f8499"; font.pixelSize: 10; font.letterSpacing: 0.9 }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Mount the webcam at or near screen height.\nFace the camera with your entire face in frame.\nAvoid strong light directly behind your head.\nKeep the camera unobstructed and seated at a comfortable distance.\nGlasses are supported, but avoid strong reflections."
                                    color: "#a6b7c9"
                                    font.pixelSize: 12
                                    lineHeight: 1.35
                                    wrapMode: Text.WordWrap
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835" }
                                Text { text: "DRIVER CONTROLS"; color: "#6f8499"; font.pixelSize: 10; font.letterSpacing: 0.9 }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Exposure, brightness, and contrast controls are not implemented in this build. The camera preview is mirrored by default and can be changed in Settings."
                                    color: "#7f93a7"
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }
                    }
                }

                // =========================================================
                // 08 Settings
                // =========================================================
                Item {
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        Panel {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 460
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 11
                                Text {
                                    text: "PREVIEW & OUTPUT"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                DsCheck {
                                    Layout.fillWidth: true
                                    label: "Show facial landmarks and face box in the preview"
                                    checked: app.landmarksVisible
                                    onToggledByUser: function(value) { app.landmarksVisible = value }
                                }
                                DsCheck {
                                    Layout.fillWidth: true
                                    label: "Mirror the camera preview"
                                    checked: app.mirrorPreview
                                    onToggledByUser: function(value) { app.mirrorPreview = value }
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 3; Layout.bottomMargin: 3 }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text { text: "Output protocol"; color: "#b6c5d5"; font.pixelSize: 12; Layout.preferredWidth: 150 }
                                    DsCombo {
                                        Layout.fillWidth: true
                                        optionModel: app.outputModes
                                        currentIndex: app.outputModes.indexOf(app.outputMode)
                                        onActivated: app.outputMode = app.outputModes[currentIndex]
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text { text: "UDP destination port"; color: "#b6c5d5"; font.pixelSize: 12; Layout.preferredWidth: 150 }
                                    TextField {
                                        id: portField
                                        Layout.preferredWidth: 140
                                        implicitHeight: 34
                                        text: app.outputPort
                                        color: "#e8eef5"
                                        font.pixelSize: 12
                                        font.family: "monospace"
                                        validator: IntValidator { bottom: 1; top: 65535 }
                                        background: Rectangle { radius: 4; color: "#131c26"; border.color: activeFocus ? "#355b82" : "#263648" }
                                        onEditingFinished: {
                                            var parsed = parseInt(text);
                                            if (!isNaN(parsed)) {
                                                app.outputPort = parsed;
                                            }
                                            text = app.outputPort;
                                        }
                                    }
                                    Text {
                                        text: app.outputMode === "Direct shared memory" ? "UDP disabled" : "UDP sends to 127.0.0.1" + ":" + app.outputPort
                                        color: "#71859a"
                                        font.pixelSize: 11
                                    }
                                }
                                DataRow {
                                    label: "OUTPUT STATUS"
                                    value: app.outputStatus
                                    valueColor: app.outputMode === "Off" ? "#7e91a5" : "#67b8ff"
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "OpenTrack UDP sends X, Y, Z in centimetres and yaw, pitch, roll in degrees. Output settings apply on the next processed frame. Eyes-only pauses packets when gaze is lost."
                                    color: "#6c8196"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }

                        Panel {
                            Layout.preferredWidth: 390
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 10
                                Text {
                                    text: "LOCAL DATA & PRIVACY"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                DataRow { label: "SETTINGS STORAGE"; value: "Local QSettings store" }
                                DataRow { label: "VIDEO UPLOAD"; value: "None" }
                                DataRow { label: "CLOUD INFERENCE"; value: "None" }
                                DataRow { label: "ACCOUNT REQUIRED"; value: "No" }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Drive-Sight processes frames locally. Stopping tracking releases the camera. No camera recording is saved by default, and no telemetry or advertising is included."
                                    color: "#7f93a7"
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835" }
                                Text {
                                    text: "ACTIVE MODEL"
                                    color: "#6f8499"
                                    font.pixelSize: 10
                                    font.letterSpacing: 0.9
                                }
                                Text {
                                    text: app.modelName
                                    color: "#cfdce9"
                                    font.pixelSize: 12
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Face geometry is estimated with OpenCV solvePnP and a generic five-point face model. Per-camera intrinsic calibration is planned."
                                    color: "#6c8196"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }
                    }
                }

                // =========================================================
                // 09 Diagnostics
                // =========================================================
                Item {
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 14

                        Panel {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 440
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 8
                                Text {
                                    text: "LIVE PERFORMANCE"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                DataRow { label: "TRACKING STATUS"; value: app.status }
                                DataRow { label: "FACE DETECTED"; value: app.faceFound ? "Yes" : "No"; valueColor: app.faceFound ? "#6dcba4" : "#f5b455" }
                                DataRow { label: "TRACKING CONFIDENCE"; value: app.faceFound ? Math.round(app.confidence * 100) + "%" : "—" }
                                DataRow { label: "REPROJECTION ERROR"; value: app.faceFound ? app.reprojectionErrorPx.toFixed(2) + " px" : "—" }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 3; Layout.bottomMargin: 3 }
                                DataRow { label: "CAPTURE FPS"; value: app.captureFps.toFixed(2) + " fps" }
                                DataRow { label: "PROCESSING FPS"; value: app.processingFps.toFixed(2) + " fps" }
                                DataRow { label: "INFERENCE TIME"; value: app.inferenceMs.toFixed(2) + " ms (EMA)" }
                                DataRow { label: "PROCESSING TIME"; value: app.processingMs.toFixed(2) + " ms (EMA)" }
                                DataRow { label: "END-TO-END LATENCY"; value: app.latencyMs.toFixed(2) + " ms (EMA)" }
                                DataRow { label: "CAPTURED FRAMES"; value: app.capturedFrames.toFixed(0) }
                                DataRow { label: "PROCESSED FRAMES"; value: app.processedFrames.toFixed(0) }
                                DataRow { label: "DROPPED FRAMES"; value: app.droppedFrames.toFixed(0); valueColor: app.droppedFrames > 0 ? "#f5b455" : "#e8eef5" }
                                Item { Layout.fillHeight: true }
                            }
                        }

                        Panel {
                            Layout.preferredWidth: 410
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 8
                                Text {
                                    text: "PIPELINE & VALIDATION"
                                    color: "#a9b9ca"
                                    font.pixelSize: 11
                                    font.bold: true
                                    font.letterSpacing: 1.1
                                }
                                DataRow { label: "VISION BACKEND"; value: app.backendInfo; labelWidth: 128 }
                                DataRow { label: "CAMERA BACKEND"; value: app.cameraBackend; labelWidth: 128 }
                                DataRow { label: "NEGOTIATED FORMAT"; value: app.actualFormatText; labelWidth: 128 }
                                DataRow { label: "OUTPUT"; value: app.outputStatus; labelWidth: 128 }
                                DataRow { label: "NEUTRAL STATE"; value: app.headCalibrated ? "Captured" : "Not set"; labelWidth: 128 }
                                DataRow { label: "LAST ERROR"; value: app.lastError.length > 0 ? app.lastError : "None"; valueColor: app.lastError.length > 0 ? "#f5b455" : "#7f93a7"; labelWidth: 128 }
                                Rectangle { Layout.fillWidth: true; height: 1; color: "#1c2835"; Layout.topMargin: 3; Layout.bottomMargin: 3 }
                                Text {
                                    text: "UDP RECEIVER"
                                    color: "#6f8499"
                                    font.pixelSize: 10
                                    font.letterSpacing: 0.9
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "drive_sight_udp_receiver --port " + app.outputPort + " --count 10 --timeout 5"
                                    color: "#9ec5ea"
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    wrapMode: Text.WrapAnywhere
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "The receiver prints x, y, z (cm) and yaw, pitch, roll (degrees) from real output packets. It validates protocol data without a running game."
                                    color: "#71859a"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: "Performance numbers come from the live processing loop. No estimated or synthetic values are shown."
                                    color: "#5f7388"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                                Item { Layout.fillHeight: true }
                            }
                        }
                    }
                }

                Item {
                    Panel {
                        anchors.fill: parent; anchors.margins: 18
                        ColumnLayout {
                            anchors.centerIn: parent
                            width: Math.min(680, parent.width - 60)
                            spacing: 14
                            Text { text: "Global hotkeys"; font.pixelSize: 22; color: window.cText }
                            Text { text: "Optional • Click a binding and press a shortcut. Escape cancels."; color: window.cMuted }
                            Repeater {
                                model: ["Start / stop tracking", "Pause / resume output", "Recenter", "Toggle head tracking", "Toggle eye tracking"]
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { Layout.fillWidth: true; text: modelData; color: window.cText; font.pixelSize: 14 }
                                    DsButton {
                                        Layout.preferredWidth: 210
                                        primary: hotkeys.recording === index
                                        text: primary ? "Press keys…" : hotkeys.bindings[index]
                                        onClicked: hotkeys.record(index)
                                    }
                                    DsButton { text: "Clear"; onClicked: hotkeys.clear(index) }
                                }
                            }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: window.cWarn; text: hotkeys.feedback }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: window.cMuted
                                text: "Pause keeps the webcam and calibration active while suspending game output. Complete eye calibration before enabling eyes. Turning off the last active input pauses output." }
                            Text { text: "Axis inversion"; font.pixelSize: 16; color: window.cText }
                            RowLayout {
                                spacing: 32
                                DsCheck { label: "Invert yaw"; checked: app.invertYaw; onToggledByUser: function(v) { app.invertYaw = v } }
                                DsCheck { label: "Invert pitch"; checked: app.invertPitch; onToggledByUser: function(v) { app.invertPitch = v } }
                                DsCheck { label: "Invert roll"; checked: app.invertRoll; onToggledByUser: function(v) { app.invertRoll = v } }
                            }
                            RowLayout {
                                spacing: 32
                                DsCheck { label: "Invert X"; checked: app.invertX; onToggledByUser: function(v) { app.invertX = v } }
                                DsCheck { label: "Invert Y"; checked: app.invertY; onToggledByUser: function(v) { app.invertY = v } }
                                DsCheck { label: "Invert Z"; checked: app.invertZ; onToggledByUser: function(v) { app.invertZ = v } }
                            }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: releaseNotes
        anchors.centerIn: parent
        width: 620; height: 480; modal: true
        title: "Release notes"
        standardButtons: Dialog.Close
        ScrollView {
            anchors.fill: parent
            TextArea { text: updates.notes; readOnly: true; wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText }
        }
    }

    // Position the peripheral targets relative to the whole window.
    Rectangle {
        visible: window.currentPage === 2 && app.tracking && app.eyeStep > 0 && app.eyeStep < 5
        z: 10
        width: 24; height: 24; radius: 12
        x: (app.eyeStep === 1 ? 0.04 : app.eyeStep === 2 ? 0.96 : 0.5) * parent.width - radius
        y: (app.eyeStep === 3 ? 0.07 : app.eyeStep === 4 ? 0.93 : 0.5) * parent.height - radius
        color: "#0b0e12"
        border.color: app.collectingEyes ? window.cSuccess : window.cAccent
        border.width: 2
        Rectangle {
            anchors.centerIn: parent
            width: 8; height: 8; radius: 4
            color: parent.border.color
        }
    }
}
