import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The periodic table: click an element to read its details and watch its
// electrons go round in a Bohr model. Colours mark the kind of element.
Item {
    id: table

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1
    property int selected: 26

    readonly property var cells: (translator.language, chemistry.elements())
    readonly property var detail: (translator.language, chemistry.element(selected))

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }
    function focusEntry() { search.input.forceActiveFocus(); }

    // Find by symbol, name or number: "fe", "iron", "26".
    function find(text) {
        const query = text.trim().toLowerCase();
        if (query === "")
            return;
        for (const cell of cells) {
            if (String(cell.z) === query || cell.symbol.toLowerCase() === query) {
                selected = cell.z;
                return;
            }
        }
        for (const cell of cells) {
            if (cell.name.toLowerCase().startsWith(query)) {
                selected = cell.z;
                return;
            }
        }
    }

    Settings {
        category: "periodicTable"
        property alias selected: table.selected
    }

    // Arrow keys walk the table.
    Keys.onPressed: function(event) {
        const step = { [Qt.Key_Left]: -1, [Qt.Key_Right]: 1 }[event.key];
        if (step !== undefined) {
            selected = Math.min(118, Math.max(1, selected + step));
            event.accepted = true;
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: table.scaled(10)

        RowLayout {
            Layout.fillWidth: true
            spacing: table.scaled(10)

            ExpressionField {
                id: search
                Layout.preferredWidth: Math.min(table.width * 0.4, table.scaled(320))
                placeholder: qsTr("Find: Fe, iron, 26")
                pageColor: table.pageColor
                inkColor: table.inkColor
                accentColor: table.accentColor
                fontPixelSize: table.scaled(14)
                onTextChanged: table.find(text)
                onAccepted: table.find(text)
            }

            // The kinds of element, as a key to the colours.
            Flow {
                Layout.fillWidth: true
                spacing: table.scaled(8)
                Repeater {
                    model: {
                        const seen = [];
                        const list = [];
                        for (const cell of table.cells) {
                            if (seen.indexOf(cell.category) < 0) {
                                seen.push(cell.category);
                                list.push({ name: cell.category, color: cell.color });
                            }
                        }
                        return list;
                    }
                    Row {
                        spacing: table.scaled(4)
                        Rectangle {
                            width: table.scaled(10)
                            height: width
                            radius: 2
                            anchors.verticalCenter: parent.verticalCenter
                            color: modelData.color
                        }
                        Text {
                            text: modelData.name
                            color: table.mixColors(table.pageColor, table.inkColor, 0.65)
                            font.family: "iA Writer Mono S"
                            font.pixelSize: table.scaled(10)
                        }
                    }
                }
            }
        }

        // The table itself: 18 columns, 7 periods, a gap, then the f-block.
        Item {
            id: grid
            Layout.fillWidth: true
            // As large as fits, leaving room below for the chosen element.
            readonly property real cell: Math.max(14, Math.min(width / 18, (table.height - table.scaled(60) - table.scaled(210)) / 9.6))
            Layout.preferredHeight: cell * 9.6

            Repeater {
                model: table.cells
                Rectangle {
                    readonly property bool chosen: modelData.z === table.selected
                    x: modelData.column * grid.cell + (grid.width - grid.cell * 18) / 2
                    y: (modelData.row >= 8 ? modelData.row + 0.6 - 1 : modelData.row) * grid.cell
                    width: grid.cell - 2
                    height: grid.cell - 2
                    radius: Math.min(4, width * 0.1)
                    color: chosen ? modelData.color
                                  : table.mixColors(table.pageColor, Qt.color(modelData.color), cellHit.containsMouse ? 0.62 : 0.4)
                    border.width: chosen ? 2 : 0
                    border.color: table.inkColor
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name

                    Text {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.margins: 2
                        visible: grid.cell > 30
                        text: modelData.z
                        color: parent.chosen ? table.pageColor : table.mixColors(table.pageColor, table.inkColor, 0.7)
                        font.family: "iA Writer Mono S"
                        font.pixelSize: Math.max(7, grid.cell * 0.2)
                    }
                    Text {
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: grid.cell > 30 ? grid.cell * 0.08 : 0
                        text: modelData.symbol
                        color: parent.chosen ? table.pageColor : table.inkColor
                        font.family: "iA Writer Mono S"
                        font.pixelSize: Math.max(8, grid.cell * 0.36)
                        font.bold: true
                    }
                    MouseArea {
                        id: cellHit
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            table.selected = modelData.z;
                            table.forceActiveFocus();
                        }
                        ToolTip.visible: containsMouse
                        ToolTip.delay: 400
                        ToolTip.text: modelData.z + " · " + modelData.name
                    }
                }
            }
        }

        // The chosen element: its facts beside its atom.
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: table.scaled(14)

            Flickable {
                Layout.preferredWidth: Math.max(table.scaled(260), table.width * 0.4)
                Layout.fillHeight: true
                contentHeight: facts.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: facts
                    width: parent.width
                    spacing: table.scaled(6)

                    Row {
                        spacing: table.scaled(12)
                        Rectangle {
                            width: table.scaled(64)
                            height: width
                            radius: 8
                            color: table.detail.color || table.accentColor
                            Text {
                                anchors.centerIn: parent
                                text: table.detail.symbol || ""
                                color: table.pageColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: table.scaled(28)
                                font.bold: true
                            }
                        }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            Text {
                                text: table.detail.name || ""
                                color: table.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: table.scaled(20)
                                font.bold: true
                            }
                            Text {
                                text: table.detail.category || ""
                                color: table.detail.color || table.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: table.scaled(12)
                            }
                        }
                    }

                    Repeater {
                        model: table.detail.ok ? [
                            { name: qsTr("Atomic number"), value: String(table.detail.z) },
                            { name: qsTr("Atomic mass"), value: table.detail.massText + " u" },
                            { name: qsTr("Period · group · block"),
                              value: table.detail.period + " · " + (table.detail.group > 0 ? table.detail.group : "—")
                                     + " · " + table.detail.block },
                            { name: qsTr("Electron configuration"), value: table.detail.configuration },
                            { name: qsTr("Electrons per shell"), value: table.detail.shells },
                            { name: qsTr("Valence electrons"),
                              value: table.detail.valence !== undefined ? String(table.detail.valence) : "—" }
                        ] : []
                        Column {
                            width: facts.width
                            Text {
                                text: modelData.name
                                color: table.mixColors(table.pageColor, table.inkColor, 0.55)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: table.scaled(11)
                            }
                            Text {
                                width: parent.width
                                text: modelData.value
                                wrapMode: Text.Wrap
                                color: table.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: table.scaled(15)
                            }
                        }
                    }
                }
            }

            SceneCanvas {
                id: atomView
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: table.scaled(120)
                animated: true
                scene: visible ? chemistry.atom(table.selected, phase) : []
                caption: (table.detail.symbol || "") + " · " + qsTr("Bohr model")
                pageColor: table.pageColor
                inkColor: table.inkColor
                fontPixelSize: table.scaled(12)
            }
        }
    }
}
