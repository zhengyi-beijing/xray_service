import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import com.xray 1.0

ApplicationWindow {
    id: root
    visible: true
    width: 980
    height: 640
    title: "MonoblockX - X3943"

    RayClientBackend { id: backend }

    Connections {
        target: backend
        function onConnectedChanged() {
            if (backend.connected) {
                // Query status immediately after connection
                backend.queryStatus()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Tab bar at top
        TabBar {
            id: tabBar
            Layout.fillWidth: true
            TabButton { text: "Main" }
            TabButton { text: "Options" }
            TabButton { text: "Seasoning" }
            TabButton { text: "Pulse Timer" }
            TabButton { text: "About" }
        }

        // Content area
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabBar.currentIndex

            // Main tab
            Item {
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    // Left column: Readbacks + Setpoints
                    ColumnLayout {
                        Layout.preferredWidth: 320
                        spacing: 12

                        GroupBox {
                            title: "Readbacks"
                            Layout.fillWidth: true
                            
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 64
                                    color: "#f0f0f0"
                                    radius: 4
                                    border.width: 1

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 6
                                        spacing: 4

                                        Label {
                                            text: "KV Readback"
                                            font.bold: true
                                            font.pixelSize: 11
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: 28
                                            color: "#3a8f3a"
                                            radius: 3

                                            Label {
                                                anchors.centerIn: parent
                                                text: backend.currentVoltage.toFixed(1)
                                                color: "white"
                                                font.pixelSize: 14
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 64
                                    color: "#f0f0f0"
                                    radius: 4
                                    border.width: 1

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 6
                                        spacing: 4

                                        Label {
                                            text: "mA Readback"
                                            font.bold: true
                                            font.pixelSize: 11
                                        }

                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: 28
                                            color: "#3a8f3a"
                                            radius: 3

                                            Label {
                                                anchors.centerIn: parent
                                                text: backend.currentCurrent.toFixed(1)
                                                color: "white"
                                                font.pixelSize: 14
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        GroupBox {
                            title: "Setpoints"
                            Layout.fillWidth: true

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                RowLayout {
                                    spacing: 8
                                    Layout.fillWidth: true

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Label { text: "KV Setpoint"; font.bold: true; font.pixelSize: 11 }
                                        SpinBox {
                                            id: kvSet
                                            from: 0
                                            to: 160
                                            stepSize: 1
                                            value: backend.currentVoltage
                                            Layout.fillWidth: true
                                        }
                                    }

                                    Button {
                                        text: "Set"
                                        Layout.alignment: Qt.AlignBottom
                                        onClicked: backend.setVoltage(kvSet.value)
                                    }
                                }

                                RowLayout {
                                    spacing: 8
                                    Layout.fillWidth: true

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Label { text: "mA Setpoint"; font.bold: true; font.pixelSize: 11 }
                                        SpinBox {
                                            id: maSet
                                            from: 0
                                            to: 5000
                                            stepSize: 10
                                            value: backend.currentCurrent
                                            Layout.fillWidth: true
                                        }
                                    }

                                    Button {
                                        text: "Set"
                                        Layout.alignment: Qt.AlignBottom
                                        onClicked: backend.setCurrent(maSet.value)
                                    }
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }

                    // Center column: HV Status and X-Ray Control
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 16

                        GroupBox {
                            title: "HV Status"
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 20

                                // Warning triangle
                                Canvas {
                                    id: triangleCanvas
                                    width: 180
                                    height: 160
                                    onPaint: {
                                        var ctx = getContext("2d");
                                        ctx.clearRect(0, 0, width, height);
                                        ctx.beginPath();
                                        ctx.moveTo(width/2, 8);
                                        ctx.lineTo(width - 8, height - 8);
                                        ctx.lineTo(8, height - 8);
                                        ctx.closePath();
                                        ctx.fillStyle = "#ffd966";
                                        ctx.fill();
                                        ctx.lineWidth = 4;
                                        ctx.strokeStyle = "#000000";
                                        ctx.stroke();
                                        ctx.fillStyle = "#000000";
                                        ctx.font = "bold 28px Sans";
                                        ctx.textAlign = "center";
                                        ctx.fillText("!", width/2, height/2 + 10);
                                    }
                                }

                                Item { height: 10 }
                            }
                        }

                        GroupBox {
                            title: "X-Ray Control"
                            Layout.fillWidth: true

                            Rectangle {
                                width: 180
                                height: 120
                                anchors.horizontalCenter: parent.horizontalCenter
                                radius: 8
                                color: backend.xrayOn ? "#cc0000" : "#666666"
                                border.width: 3
                                border.color: "#333333"

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 12
                                    spacing: 8

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        radius: 6
                                        color: backend.xrayOn ? "#ff3333" : "#333333"

                                        Label {
                                            anchors.centerIn: parent
                                            text: backend.xrayOn ? "●" : "○"
                                            font.pixelSize: 48
                                            color: "white"
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: backend.setEnable(!backend.xrayOn)
                                        }
                                    }

                                    Label {
                                        text: backend.xrayOn ? "— ON" : "○ OFF"
                                        color: "white"
                                        font.bold: true
                                        font.pixelSize: 16
                                        Layout.alignment: Qt.AlignHCenter
                                    }
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }

                    // Right column: Fault Indicators
                    ColumnLayout {
                        Layout.preferredWidth: 280
                        spacing: 12

                        GroupBox {
                            title: "Fault Indicators"
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ScrollView {
                                anchors.fill: parent
                                clip: true

                                ColumnLayout {
                                    width: parent.width
                                    spacing: 6

                                    Repeater {
                                        model: ["Over Temp", "Arc Fault", "MA High", "MA Low", "KV Low", "KV High", "Watchdog", "Power Limit", "Interlock"]
                                        
                                        delegate: RowLayout {
                                            spacing: 8
                                            Layout.fillWidth: true

                                            Rectangle {
                                                width: 18
                                                height: 18
                                                radius: 9
                                                color: "#444444"
                                                border.width: 1
                                                border.color: "#666666"
                                            }

                                            Label {
                                                text: modelData
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        Button {
                            text: "Reset Faults"
                            Layout.fillWidth: true
                            onClicked: backend.clearFault()
                        }
                    }
                }
            }

            // Options tab
            Item {
                Label {
                    anchors.centerIn: parent
                    text: "Options (not implemented)"
                    font.pixelSize: 16
                    color: "#666666"
                }
            }

            // Seasoning tab
            Item {
                Label {
                    anchors.centerIn: parent
                    text: "Seasoning (not implemented)"
                    font.pixelSize: 16
                    color: "#666666"
                }
            }

            // Pulse Timer tab
            Item {
                Label {
                    anchors.centerIn: parent
                    text: "Pulse Timer (not implemented)"
                    font.pixelSize: 16
                    color: "#666666"
                }
            }

            // About tab
            Item {
                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 12

                    Label {
                        text: "MonoblockX - X3943"
                        font.pixelSize: 18
                        font.bold: true
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Label {
                        text: "X-Ray Source Control"
                        font.pixelSize: 14
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Label {
                        text: "Device: " + backend.deviceId
                        font.pixelSize: 12
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Label {
                        text: "Host: " + backend.host + ":" + backend.port
                        font.pixelSize: 12
                        Layout.alignment: Qt.AlignHCenter
                    }
                }
            }
        }

        // Bottom status bar
        Rectangle {
            Layout.fillWidth: true
            height: 32
            color: "#ffd700"
            border.width: 1
            border.color: "#999999"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 12

                Label {
                    text: "Device:"
                    font.bold: true
                }

                ComboBox {
                    id: deviceCombo
                    model: ["dev0", "dev1"]
                    currentIndex: model.indexOf(backend.deviceId)
                    enabled: !backend.connected
                    Layout.preferredWidth: 100
                    onCurrentTextChanged: {
                        if (currentText) {
                            backend.deviceId = currentText
                        }
                    }
                }

                Label {
                    text: "|"
                    font.bold: true
                }

                Label {
                    text: "Com Status:"
                    font.bold: true
                }

                Label {
                    text: backend.statusMessage.length > 0 ? backend.statusMessage : (backend.connected ? "Connected" : "Waiting...")
                    Layout.fillWidth: true
                }

                Button {
                    text: backend.connected ? "Disconnect" : "Connect"
                    onClicked: {
                        if (backend.connected) {
                            backend.disconnectFromServer()
                        } else {
                            backend.connectToServer()
                        }
                    }
                }
            }
        }

        // Timer for periodic status updates
        Timer {
            id: statusTimer
            interval: 500  // Query status every 500ms
            running: backend.connected
            repeat: true
            onTriggered: backend.queryStatus()
        }
    }
}
