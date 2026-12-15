import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: Math.min(1340, Screen.desktopAvailableWidth)
    height: Math.min(860, Screen.desktopAvailableHeight)
    minimumWidth: 1000
    minimumHeight: 660
    visible: true
    title: "Drive-Sight"
    color: "#0b1017"
    font.family: "Segoe UI"
    font.pixelSize: 14
    palette.window: pane
    palette.windowText: ink
    palette.base: "#101923"
    palette.text: ink
    palette.button: "#1f2c3e"
    palette.buttonText: ink
    palette.highlight: "#2f7be2"
    palette.highlightedText: "#ffffff"
    palette.mid: edge
    palette.dark: edge
    palette.light: edge

    readonly property color pane: "#121b27"
    readonly property color edge: "#263548"
    readonly property color ink: "#edf5ff"
    readonly property color dim: "#98abc1"
    readonly property color blue: "#68bdff"
    readonly property color mint: "#58ddc7"
    readonly property color amber: "#ffbe79"
    readonly property bool compact: height < 775
    readonly property int pad: compact ? 16 : 23
    readonly property bool ready: app.tracking && app.eyeStep === 5
    readonly property bool live: ready && app.cameraConnected && !app.paused
    property int currentPage: 0
    property bool wasMaximized: false
    property bool wasFullscreen: false
    property bool runningGuide: false
    property bool centerWasPending: false
    property string toast: ""
    function tell(message) { toast = message; toastTimer.restart() }
    Timer { id: toastTimer; interval: 3200; onTriggered: win.toast = "" }
    onCurrentPageChanged: if (hotkeys.recording >= 0) hotkeys.record(-1)

    component Txt: Text {
        color: win.ink
        font.pixelSize: 14
        verticalAlignment: Text.AlignVCenter
    }
    component Muted: Txt { color: win.dim; font.pixelSize: 13; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    component Small: Txt { color: win.dim; font.pixelSize: 11; font.weight: Font.DemiBold; font.letterSpacing: 1.4 }
    component Heading: Txt { font.pixelSize: 18; font.weight: Font.DemiBold }
    component Gap: Item { Layout.fillWidth: true }
    component Spring: Item { Layout.fillHeight: true }
    component Rule: Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: win.edge }
    component Panel: Rectangle { radius: 16; color: win.pane; border.color: win.edge }
    component Dot: Rectangle { implicitWidth: 8; implicitHeight: 8; radius: 4; color: win.dim }
    component Action: Button {
        id: act
        property bool primary: false
        property bool subtle: false
        implicitHeight: 39
        leftPadding: 17; rightPadding: 17
        font.pixelSize: 13; font.weight: Font.DemiBold
        opacity: enabled ? 1 : 0.45
        background: Rectangle {
            radius: 9
            border.color: act.visualFocus ? win.ink : act.primary ? "#5cafff" : act.subtle ? "transparent" : "#324359"
            color: act.primary ? (act.down ? "#1268ce" : act.hovered ? "#3795fb" : "#1675df")
                               : act.hovered ? "#25364c" : act.subtle ? "transparent" : "#1b2839"
        }
        contentItem: Txt {
            text: act.text; font: act.font
            horizontalAlignment: Text.AlignHCenter
            color: act.subtle ? win.blue : "#f2f7ff"
            elide: Text.ElideRight
        }
    }
    component Select: ComboBox {
        id: combo
        Layout.fillWidth: true
        Layout.minimumWidth: 80
        implicitHeight: 39
        font.pixelSize: 13
        background: Rectangle {
            radius: 8; color: "#0e1620"
            border.color: combo.hovered || combo.popup.visible ? win.blue : "#334459"
        }
        contentItem: Txt {
            leftPadding: 12; rightPadding: 30
            text: combo.displayText; font: combo.font
            elide: Text.ElideRight
        }
        indicator: Txt {
            x: combo.width - 23; anchors.verticalCenter: parent.verticalCenter
            text: "▾"; color: win.dim
        }
    }
    component Toggle: CheckBox {
        id: opt
        implicitHeight: 31
        leftPadding: 0; rightPadding: 0
        indicator: Rectangle {
            width: 32; height: 18; radius: 9; anchors.verticalCenter: parent.verticalCenter
            color: opt.checked ? "#187de9" : "#36465a"
            border.color: opt.visualFocus ? win.ink : "transparent"
            Rectangle {
                width: 12; height: 12; radius: 6; y: 3; x: opt.checked ? 17 : 3
                color: opt.checked ? "white" : "#a9bbce"
            }
        }
        contentItem: Txt { leftPadding: 42; font.pixelSize: 13; text: opt.text }
    }
    component Tune: ColumnLayout {
        id: tune
        required property string label
        required property string field
        property bool percent: false
        required property real lo
        required property real hi
        property real amount: app[field] * (percent ? 100 : 1)
        Layout.fillWidth: true
        spacing: 2
        RowLayout {
            Layout.fillWidth: true
            Txt { text: tune.label; font.pixelSize: 14 }
            Gap {}
            Txt {
                text: tune.amount.toFixed(0) + (tune.percent ? "%" : "°")
                color: win.blue; font.weight: Font.DemiBold
            }
        }
        Slider {
            id: slider
            Layout.fillWidth: true
            leftPadding: 0; rightPadding: 0
            implicitHeight: 26
            from: tune.lo; to: tune.hi; value: tune.amount
            stepSize: 1; snapMode: Slider.SnapAlways
            onMoved: app.tune(tune.field, value / (tune.percent ? 100 : 1))
            background: Rectangle {
                anchors.verticalCenter: parent.verticalCenter; width: slider.availableWidth
                height: 4; radius: 2; color: "#2a3b50"
                Rectangle { width: parent.width * slider.visualPosition; height: 4; radius: 2; color: "#4aabff" }
            }
            handle: Rectangle {
                x: slider.visualPosition * (slider.availableWidth - width)
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 15; implicitHeight: 15; radius: 8
                color: slider.pressed || slider.visualFocus ? win.blue : win.ink
                border.color: "#5fbaff"; border.width: 2
            }
        }
    }
    component Iris: Canvas {
        id: iris
        property bool logo: false
        onPaint: {
            let c = getContext("2d")
            c.reset()
            c.translate(width/2, height/2)
            c.scale(width/200, width/200)
            function circle(r, stroke, lw) {
                c.beginPath(); c.arc(0,0,r,0,Math.PI*2)
                c.strokeStyle=stroke; c.lineWidth=lw; c.stroke()
            }
            if (!logo) {
                let glow = c.createRadialGradient(0,0,5,0,0,100)
                glow.addColorStop(0,"#123b61"); glow.addColorStop(1,"#00152940")
                c.fillStyle=glow; c.fillRect(-100,-100,200,200)
                circle(83,"#244963",0.65)
                for (let i=0;i<64;i++) {
                    c.rotate(Math.PI/32)
                    c.fillStyle= i%8===0 ? "#57baff" : "#295674"
                    c.fillRect(-0.65,85,1.3,i%8===0?6:2)
                }
            }
            c.beginPath()
            let a=logo?92:67
            c.moveTo(-a,0)
            c.bezierCurveTo(-a*.48,-a*.79,a*.48,-a*.79,a,0)
            c.bezierCurveTo(a*.48,a*.79,-a*.48,a*.79,-a,0)
            let gradient=c.createLinearGradient(-a,-30,a,30)
            gradient.addColorStop(0,"#62f2dc"); gradient.addColorStop(1,"#3592ff")
            c.strokeStyle=gradient; c.lineWidth=logo?11:3; c.stroke()
            circle(logo?31:23,gradient,logo?9:3)
            c.beginPath(); c.arc(0,0,logo?15:10,0,Math.PI*2); c.fillStyle="#8edfff"; c.fill()
            c.beginPath(); c.arc(8,-9,logo?6:4,0,Math.PI*2); c.fillStyle="#e1fcff"; c.fill()
        }
    }
    component HeadingBar: RowLayout {
        property alias label: titleText.text
        Layout.fillWidth: true
        spacing: 10
        Txt { id: titleText; font.pixelSize: win.compact ? 24 : 29; font.weight: Font.DemiBold; font.letterSpacing: -0.6 }
        Gap {}
    }
    component Readout: ColumnLayout {
        property alias label: statLabel.text
        property alias value: statValue.text
        Layout.fillWidth: true
        spacing: 5
        Small { id: statLabel }
        Txt { id: statValue; font.pixelSize: 16; font.weight: Font.DemiBold }
    }

    header: Rectangle {
        height: win.compact ? 58 : 70
        color: "#0c1016"
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: win.edge }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 28; anchors.rightMargin: 28
            spacing: 10
            Iris { logo: true; implicitWidth: 37; implicitHeight: 37 }
            Txt { text: "Drive-Sight"; font.pixelSize: 21; font.weight: Font.DemiBold; font.letterSpacing: -0.6 }
            Item { Layout.preferredWidth: 28 }
            Repeater {
                model: ["Tracking", "OpenTrack", "Settings"]
                Button {
                    id: tab
                    required property int index
                    required property string modelData
                    property bool selected: win.currentPage === index
                    Layout.fillHeight: true
                    implicitWidth: 108
                    background: Rectangle {
                        color: tab.hovered || tab.visualFocus ? "#151f2c" : "transparent"
                        Rectangle {
                            anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter
                            width: parent.width - 22; height: 3; radius: 1; color: win.blue
                            visible: tab.selected
                        }
                    }
                    contentItem: Txt {
                        text: tab.modelData; horizontalAlignment: Text.AlignHCenter
                        font.weight: Font.DemiBold; color: tab.selected ? win.blue : win.dim
                    }
                    onClicked: win.currentPage = index
                }
            }
            Gap {}
            Dot { color: app.listener ? win.mint : win.amber }
            Txt { text: app.listener ? "OpenTrack listening" : "Check OpenTrack"; font.pixelSize: 13; color: app.listener ? win.mint : win.amber }
            Txt { text: "UDP " + app.outputPort; color: win.dim; font.pixelSize: 12 }
        }
    }
    StackLayout {
        anchors.fill: parent
        anchors.margins: win.compact ? 18 : 28
        currentIndex: win.currentPage
        ColumnLayout {
            spacing: win.compact ? 12 : 20
            HeadingBar {
                label: "Eye tracking"
                Select {
                    Layout.preferredWidth: 155
                    Layout.maximumWidth: 155
                    model: ["Both eyes", "Left eye only", "Right eye only"]
                    currentIndex: app.eyeSource
                    onActivated: app.eyeSource = currentIndex
                    ToolTip.visible: hovered
                    ToolTip.text: "Choose your own left or right eye. Each selection has its own calibration."
                }
                Action { text: app.paused ? "Resume" : "Pause"; visible: app.tracking; onClicked: app.shortcut(1) }
                Action { text: app.recenterPending ? "Hold still…" : "Recenter"; enabled: win.ready && !app.recenterPending && app.cameraConnected; onClicked: app.recenter() }
                Action {
                    text: app.tracking ? "Stop camera" : "Start camera"
                    primary: !app.tracking
                    enabled: app.tracking || app.hasCamera
                    onClicked: app.shortcut(0)
                }
            }
            RowLayout {
                Layout.fillHeight: true
                spacing: win.compact ? 15 : 20
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: win.compact ? 14 : 18
                    Panel {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: win.pad
                            spacing: 13
                            RowLayout {
                                Layout.fillWidth: true
                                Heading { text: "Camera" }
                                Gap {}
                                Select {
                                    Layout.maximumWidth: 355
                                    model: app.cameras; currentIndex: app.cameraSelection
                                    displayText: app.hasCamera ? currentText : "No camera found"
                                    onActivated: app.cameraSelection = currentIndex
                                }
                            }
                            Rectangle {
                                id: viewport
                                Layout.fillWidth: true; Layout.fillHeight: true
                                radius: 10; color: "#0a131f"; clip: true
                                Canvas {
                                    anchors.fill: parent
                                    visible: !app.hasPreview
                                    onPaint: {
                                        let c=getContext("2d"); c.reset()
                                        let g=c.createRadialGradient(width/2,height/2,2,width/2,height/2,width*.60)
                                        g.addColorStop(0,"#102e49"); g.addColorStop(1,"#09121e")
                                        c.fillStyle=g; c.fillRect(0,0,width,height)
                                        c.fillStyle="#1a3248"
                                        for(let y=height/2%22;y<height;y+=22)
                                            for(let x=width/2%22;x<width;x+=22) c.fillRect(x,y,1.2,1.2)
                                    }
                                }
                                Image {
                                    anchors.fill: parent
                                    fillMode: Image.PreserveAspectFit
                                    cache: false
                                    source: app.hasPreview ? "image://frame/" + app.previewRevision : ""
                                }
                                Repeater {
                                    model: 4
                                    Item {
                                        required property int index
                                        width: 21; height: 21
                                        x: index%2 ? viewport.width-width-18 : 18
                                        y: index>1 ? viewport.height-height-18 : 18
                                        rotation: [0,90,270,180][index]
                                        Rectangle { width: 21; height: 2; color: "#4684b5" }
                                        Rectangle { width: 2; height: 21; color: "#4684b5" }
                                    }
                                }
                                Column {
                                    visible: !app.hasPreview
                                    anchors.centerIn: parent
                                    width: parent.width - 66; spacing: 8
                                    Iris {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: Math.max(56,Math.min(176,viewport.height-108)); height: width
                                    }
                                    Txt {
                                        width: parent.width; horizontalAlignment: Text.AlignHCenter
                                        text: app.lastError ? app.status : app.tracking ? app.status : app.hasCamera ? "Camera is off" : "No camera detected"
                                        font.pixelSize: 18; font.weight: Font.DemiBold
                                    }
                                    Muted {
                                        width: parent.width; horizontalAlignment: Text.AlignHCenter
                                        text: app.lastError || (app.tracking ? "Waiting for a frame from your webcam." : app.hasCamera ? "Start the camera to check your eyes and calibrate." : "Connect a webcam, then refresh the list in Settings.")
                                        color: app.lastError ? win.amber : win.dim
                                    }
                                }
                                Rectangle {
                                    anchors.top: parent.top; anchors.left: parent.left; anchors.margins: 16
                                    visible: app.hasPreview
                                    width: badge.implicitWidth + 24; height: 31; radius: 15; color: "#de081320"
                                    RowLayout {
                                        id: badge; anchors.centerIn: parent
                                        Dot { color: app.eyesVisible ? win.mint : win.amber }
                                        Txt { text: app.status; font.pixelSize: 12 }
                                    }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true; spacing: 20
                                Dot { color: app.eyesVisible ? win.mint : app.cameraConnected ? win.amber : win.dim }
                                Txt { text: app.eyesVisible ? ["Both eyes visible","Left eye visible","Right eye visible"][app.eyeSource] : app.cameraConnected ? "Waiting for eye signal" : "No eye signal"; font.pixelSize: 13 }
                                Gap {}
                                Txt { text: app.cameraConnected ? app.processingFps.toFixed(0) + " FPS" : "— FPS"; color: win.dim; font.pixelSize: 12 }
                                Txt { text: app.cameraConnected ? app.latencyMs.toFixed(0) + " ms" : "— ms"; color: win.dim; font.pixelSize: 12 }
                            }
                        }
                    }
                    Panel {
                        Layout.fillWidth: true; Layout.preferredHeight: win.compact ? 125 : 163
                        RowLayout {
                            anchors.fill: parent; anchors.margins: win.pad; spacing: 22
                            ColumnLayout {
                                Layout.fillWidth: true; Layout.fillHeight: true
                                Heading { text: "Gaze output" }
                                Muted { text: app.tracking ? app.outputStatus : "OpenTrack UDP  ·  127.0.0.1"; color: app.tracking && !app.paused && win.ready ? win.mint : win.dim }
                                Spring {}
                                RowLayout {
                                    Layout.fillWidth: true
                                    Readout { Layout.minimumWidth: 110; label: "HORIZONTAL"; value: win.live ? app.yawDeg.toFixed(1) + "°" : "—" }
                                    Readout { label: "VERTICAL"; value: win.live ? app.pitchDeg.toFixed(1) + "°" : "—" }
                                }
                            }
                            Rectangle {
                                id: field
                                Layout.fillHeight: true
                                Layout.preferredWidth: Math.min(300,viewport.width * 0.43)
                                color: "#0b1521"; radius: 9; border.color: "#27384c"
                                Rectangle { anchors.centerIn: parent; width: parent.width-22; height: 1; color: "#2d445c" }
                                Rectangle { anchors.centerIn: parent; height: parent.height-16; width: 1; color: "#2d445c" }
                                Rectangle {
                                    anchors.centerIn: parent; radius: 6
                                    width: (parent.width-22)*app.deadzone; height: (parent.height-16)*app.deadzone
                                    color: "#1554b8ff"; border.color: "#355e86"; visible: app.deadzone > 0
                                }
                                Rectangle {
                                    width: 18; height: 18; radius: 9; color: "#3658ddc7"; visible: win.live
                                    x: field.width/2 - 9 + app.yawDeg/app.horizontal * (field.width/2-12)
                                    y: field.height/2 - 9 - app.pitchDeg/app.vertical * (field.height/2-10)
                                    Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: win.mint }
                                }
                            }
                        }
                    }
                }
                Panel {
                    Layout.preferredWidth: Math.min(440,win.width * .34)
                    Layout.fillHeight: true
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: win.pad
                        spacing: win.compact ? 8 : 15
                        RowLayout {
                            Heading { text: "Gaze response" }
                            Gap {}
                            Action { text: "Reset"; subtle: true; implicitHeight: 30; rightPadding: 2; onClicked: app.resetTuning() }
                        }
                        Muted { text: "Set how far your view moves when you look toward the edges." }
                        Tune { label: "Horizontal range"; field: "horizontal"; lo: 2; hi: 40 }
                        Tune { label: "Vertical range"; field: "vertical"; lo: 1; hi: 25 }
                        Rule {}
                        Tune { label: "Smoothing"; field: "smoothing"; lo: 0; hi: 100; percent: true }
                        Tune { label: "Center dead zone"; field: "deadzone"; lo: 0; hi: 50; percent: true }
                        Muted { text: "Raise the dead zone for a steadier center. Lower smoothing for faster turns." }
                        Spring {}
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: calInfo.implicitHeight + 30
                            color: "#10263a"; border.color: "#254663"; radius: 12
                            ColumnLayout {
                                id: calInfo
                                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                anchors.margins: 15; spacing: win.compact ? 5 : 10
                                RowLayout {
                                    Layout.fillWidth: true
                                    Txt { text: "Calibration"; font.weight: Font.DemiBold; font.pixelSize: 16 }
                                    Gap {}
                                    Txt { text: win.ready ? "Ready" : app.tracking ? "5 points" : "Camera off"; color: win.ready ? win.mint : win.blue; font.pixelSize: 12 }
                                }
                                Muted {
                                    text: win.ready ? "Look straight ahead and recenter if your resting view shifts." :
                                          !app.tracking ? "Start your camera to load a saved calibration or set up a new one." :
                                          !app.eyesVisible ? "Face the webcam in even light." : "Follow five targets with your eyes. Keep your face still."
                                }
                                Action {
                                    Layout.fillWidth: true; primary: !win.ready
                                    enabled: app.cameraConnected && app.eyesVisible
                                    text: win.ready ? "Recalibrate" : "Calibrate eyes"
                                    onClicked: app.beginCalibration()
                                }
                            }
                        }
                    }
                }
            }
        }
        ColumnLayout {
            spacing: win.compact ? 12 : 20
            HeadingBar {
                label: "OpenTrack connection"
                Action { text: "Back to tracking"; onClicked: win.currentPage = 0 }
            }
            RowLayout {
                spacing: 18
                Layout.fillHeight: true
                Panel {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: win.pad
                        spacing: win.compact ? 10 : 21
                        Heading { text: "From webcam to game" }
                        Muted { text: "Drive-Sight sends horizontal and vertical gaze to OpenTrack on this PC. OpenTrack connects to your game." }
                        Rule {}
                        Repeater {
                            model: [
                                ["Choose UDP over network", "In OpenTrack, set Input to UDP over network. Open its settings and use port " + app.outputPort + "."],
                                ["Choose your game output", "Keep your working OpenTrack profile and filter. For ATS or ETS2, use freetrack 2.0 Enhanced."],
                                ["Press Start in OpenTrack", "Start the camera in Drive-Sight. Calibrate if needed, then recenter while looking forward."],
                                ["Check the preview before driving", "Confirm the OpenTrack preview follows your eyes. Launch the game and enable tracking in the cab."]
                            ]
                            RowLayout {
                                required property int index
                                required property var modelData
                                Layout.fillWidth: true; spacing: 15
                                Rectangle {
                                    Layout.alignment: Qt.AlignTop
                                    width: 33; height: 33; radius: 17
                                    color: "#19334e"
                                    Txt { anchors.centerIn: parent; text: index+1; color: win.blue; font.bold: true }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true; spacing: 5
                                    Txt { text: modelData[0]; font.weight: Font.DemiBold; font.pixelSize: 16 }
                                    Muted { text: modelData[1]; lineHeight: 1.15 }
                                }
                            }
                        }
                        Spring {}
                        Muted { text: "Use Drive-Sight to recenter. Disable automatic centering in OpenTrack if the view shifts twice." }
                    }
                }
                Panel {
                    Layout.preferredWidth: Math.min(480, win.width*.38)
                    Layout.fillHeight: true
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: win.pad; spacing: win.compact ? 10 : 17
                        Heading { text: "UDP receiver" }
                        RowLayout {
                            Dot { color: app.listener ? win.mint : win.amber }
                            Muted { text: app.bridgeMessage || "Checking receiver…"; color: app.listener ? win.mint : win.amber }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Readout { label: "DESTINATION"; value: "127.0.0.1" }
                            ColumnLayout {
                                Small { text: "PORT" }
                                TextField {
                                    id: port
                                    Layout.preferredWidth: 108
                                    text: app.outputPort.toString()
                                    selectByMouse: true; color: win.ink
                                    validator: IntValidator { bottom: 1; top: 65535 }
                                    background: Rectangle { radius: 7; color: "#0c131f"; border.color: port.activeFocus ? win.blue : win.edge }
                                    onEditingFinished: {
                                        if (acceptableInput) app.outputPort = Number(text)
                                        text = Qt.binding(function() { return app.outputPort.toString() })
                                    }
                                    onActiveFocusChanged: if (!activeFocus && !acceptableInput) text = Qt.binding(function() { return app.outputPort.toString() })
                                }
                            }
                        }
                        Rule {}
                        RowLayout { Txt { text: "Output" } Gap {} Muted { text: app.tracking ? app.outputStatus : "Stopped"; horizontalAlignment: Text.AlignRight } }
                        RowLayout { Txt { text: "Packets sent" } Gap {} Txt { text: app.sentPackets.toString(); color: win.blue } }
                        Muted { text: "The packet count confirms local sends. Verify movement in the OpenTrack preview." }
                        Spring {}
                        Rule {}
                        Heading { text: "Optional truck profile" }
                        Muted { text: "Already connected? Keep your current profile. For a fresh start, close OpenTrack and create Drive-Sight Eyes.ini in Documents. Existing profiles are preserved." }
                        Action { text: "Create OpenTrack profile"; Layout.fillWidth: true; onClicked: app.configureTruck() }
                        Muted { visible: !!app.setupMessage; text: app.setupMessage; color: win.blue }
                    }
                }
            }
        }

        ColumnLayout {
            spacing: win.compact ? 12 : 20
            HeadingBar {
                label: "Settings"
                Txt { text: "Drive-Sight  " + app.version; color: win.dim; font.pixelSize: 13 }
            }
            RowLayout {
                Layout.fillHeight: true; spacing: 18
                Panel {
                    Layout.fillHeight: true; Layout.fillWidth: true; Layout.minimumWidth: 440; Layout.preferredWidth: 480
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: win.pad; spacing: win.compact ? 9 : 16
                        Heading { text: "Webcam" }
                        RowLayout {
                            Layout.fillWidth: true
                            Select {
                                model: app.cameras; currentIndex: app.cameraSelection
                                displayText: app.hasCamera ? currentText : "No camera found"
                                onActivated: app.cameraSelection = currentIndex
                            }
                            Action { text: "Refresh"; onClicked: app.refreshCameras() }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Select { model: app.resolutionLabels; currentIndex: app.resolutionIndex; onActivated: app.resolutionIndex = currentIndex }
                            Select { model: app.fpsLabels; currentIndex: app.fpsIndex; onActivated: app.fpsIndex = currentIndex }
                        }
                        Muted { text: "Changing format restarts capture. Refresh stops the camera. Calibration is specific to each camera and resolution." }
                        Toggle { text: "Mirror the preview"; checked: app.mirrorPreview; onClicked: app.mirrorPreview = checked }
                        Toggle { text: "Highlight eye regions"; checked: app.landmarksVisible; onClicked: app.landmarksVisible = checked }
                        Rule {}
                        Heading { text: "Gaze direction" }
                        RowLayout {
                            spacing: 20
                            Toggle { text: "Invert horizontal"; checked: app.invertHorizontal; onClicked: app.tune("invertHorizontal", checked ? 1 : 0) }
                            Toggle { text: "Invert vertical"; checked: app.invertVertical; onClicked: app.tune("invertVertical", checked ? 1 : 0) }
                        }
                        Muted { text: "Mirroring affects only the preview. If movement is reversed, change direction here or in OpenTrack, once per axis." }
                        Spring {}
                        Rule {}
                        Small { text: "CAMERA SIGNAL" }
                        Muted { text: app.cameraConnected ? app.actualFormatText + "  ·  " + app.cameraBackend : app.lastError || app.status }
                    }
                }
                Panel {
                    Layout.fillHeight: true; Layout.fillWidth: true; Layout.minimumWidth: 450; Layout.preferredWidth: 480
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: win.pad; spacing: win.compact ? 8 : 14
                        Heading { text: "Global hotkeys" }
                        Muted { text: "Choose a binding and press a key combination. Escape cancels. All shortcuts are optional." }
                        Repeater {
                            model: ["Start / stop camera", "Pause / resume", "Recenter gaze"]
                            RowLayout {
                                required property string modelData
                                required property int index
                                Layout.fillWidth: true
                                Txt { text: modelData; font.pixelSize: 13 }
                                Gap {}
                                Action {
                                    Layout.preferredWidth: 160
                                    primary: hotkeys.recording === index
                                    text: primary ? "Press keys…" : hotkeys.bindings[index]
                                    onClicked: hotkeys.record(index)
                                    ToolTip.visible: hovered
                                    ToolTip.text: text
                                }
                                Action { text: "Clear"; subtle: true; enabled: hotkeys.bindings[index] !== "Unassigned"; onClicked: hotkeys.clear(index) }
                            }
                        }
                        Muted { text: hotkeys.feedback; visible: !!text; color: win.amber }
                        Spring {}
                        Rule {}
                        Heading { text: "Updates" }
                        Muted { text: updates.stage === 3 && app.tracking ? "Stop the camera before installing." : updates.message || "Check GitHub for a newer stable release." }
                        RowLayout {
                            Layout.fillWidth: true
                            Action {
                                text: ["Check for updates", "Please wait…", "Download update", "Install and exit"][updates.stage]
                                enabled: updates.stage !== 1 && !(updates.stage === 3 && app.tracking)
                                primary: updates.stage >= 2
                                onClicked: updates.advance()
                            }
                            Action { visible: updates.notes.length > 0; text: "Notes"; subtle: true; onClicked: notes.open() }
                            Action { visible: updates.message.length > 0 && updates.stage !== 1; text: "Manual download"; subtle: true; onClicked: updates.manual() }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: notes
        anchors.centerIn: parent
        width: 620; height: 480; modal: true
        title: "Release notes"; standardButtons: Dialog.Close
        ScrollView {
            anchors.fill: parent
            TextArea { text: updates.notes; readOnly: true; wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText }
        }
    }

    Connections {
        target: app
        function onSnapshotChanged() {
            if (app.calibrating && !win.runningGuide && !guide.cancelled) {
                win.wasMaximized = win.visibility === Window.Maximized
                win.wasFullscreen = win.visibility === Window.FullScreen
                win.runningGuide = true
                win.showFullScreen()
            } else if (!app.calibrating && win.runningGuide) {
                win.runningGuide = false
                if (!win.wasFullscreen) {
                    if (win.wasMaximized) win.showMaximized()
                    else win.showNormal()
                }
                if (app.eyeStep === 5 && !guide.cancelled) win.tell("Calibration complete  ·  Look back at the center")
                guide.cancelled = false
            }
        }
        function onStateChanged() {
            if (win.centerWasPending && app.calibrationMessage === "Tracking centered." && !app.recenterPending) {
                win.tell("Gaze centered")
            }
            win.centerWasPending = app.recenterPending
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom; anchors.bottomMargin: 26; anchors.horizontalCenter: parent.horizontalCenter
        visible: !!win.toast; radius: 18; color: "#23435f"; width: toastLabel.implicitWidth + 36; height: 40
        Txt { id: toastLabel; anchors.centerIn: parent; text: win.toast; font.weight: Font.DemiBold }
    }
    Rectangle {
        id: guide
        parent: Overlay.overlay
        anchors.fill: parent
        visible: win.runningGuide
        color: "#08101a"
        property bool cancelled: false
        property int step: Math.min(4, app.eyeStep)
        property var names: ["Center", "Left", "Right", "Top", "Bottom"]
        function cancel() { cancelled = true; app.cancelCalibration(); if (!app.cameraConnected) app.stopTracking() }
        MouseArea { anchors.fill: parent }
        Shortcut { sequence: "Escape"; enabled: guide.visible; onActivated: guide.cancel() }
        Timer {
            id: settle
            interval: 1150; repeat: true
            running: guide.visible && !guide.cancelled && app.eyesVisible && !app.collectingEyes && !app.eyeRejected
            onTriggered: app.captureEyes()
        }
        Shortcut { sequence: "Space"; enabled: guide.visible && app.eyeRejected && app.eyesVisible && !app.collectingEyes; autoRepeat: false; onActivated: app.captureEyes() }
        RowLayout {
            anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 30
            spacing: 15
            Small { text: ["CALIBRATION","LEFT EYE","RIGHT EYE"][app.eyeSource] }
            Txt { text: (guide.step+1) + " / 5"; color: win.blue }
            Repeater {
                model: 5
                Rectangle { width: 24; height: 4; radius: 2; color: index < guide.step ? win.mint : index === guide.step ? win.blue : win.edge }
            }
        }
        Action { anchors.top: parent.top; anchors.right: parent.right; anchors.margins: 24; text: "Cancel  ·  Esc"; onClicked: guide.cancel() }
        Rectangle {
            width: 58; height: 58; radius: 29
            x: (guide.step === 1 ? .075 : guide.step === 2 ? .925 : .5) * guide.width - radius
            y: (guide.step === 3 ? .09 : guide.step === 4 ? .91 : .5) * guide.height - radius
            color: "#142d46"; border.color: app.collectingEyes ? win.mint : win.blue; border.width: 2
            Rectangle {
                anchors.centerIn: parent
                width: 28 + app.eyeProgress; height: width; radius: width/2
                color: app.collectingEyes ? win.mint : win.blue
                Rectangle { anchors.centerIn: parent; width: 7; height: 7; radius: 4; color: "#07121e" }
            }
        }
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            y: guide.step === 4 ? guide.height*.23 : guide.height*.66
            spacing: 10
            Heading {
                anchors.horizontalCenter: parent.horizontalCenter
                text: !app.eyesVisible ? "Waiting for eye signal" : app.eyeRejected ? "Try this point again" :
                      app.collectingEyes ? "Hold still   " + app.eyeProgress + " / 12" : "Look at the dot   ·   " + guide.names[guide.step]
            }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter; color: win.dim
                text: app.eyeRejected ? "Keep your face still. Look at the dot and press Space to retry." :
                    "Follow the dot with your eyes. Each point is captured automatically."
            }
            Action { anchors.horizontalCenter: parent.horizontalCenter; visible: app.eyeRejected; enabled: app.eyesVisible; text: "Retry point"; onClicked: app.captureEyes() }
        }
    }
}
