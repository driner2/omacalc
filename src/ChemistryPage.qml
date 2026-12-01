import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Molar masses, balanced reactions and 3D molecules. Type a formula to see
// its mass and shape, or a reaction to balance it; then click a substance
// to see it, and give a mass to see how much of everything reacts.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1

    property int selected: 0
    property string copied: ""

    readonly property var analysis: (translator.language, chemistry.analyze(entry.text))
    readonly property var speciesList: analysis.species || []
    readonly property bool isReaction: analysis.kind === "reaction"
    readonly property var chosen: speciesList.length > 0
        ? speciesList[Math.min(selected, speciesList.length - 1)] : null
    property var detail: ({ ok: false })
    readonly property var amounts: isReaction && analysis.ok && massField.text.trim() !== ""
        ? chemistry.amounts(entry.text, Math.min(selected, speciesList.length - 1), massField.text)
        : ({ ok: false })

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }
    readonly property bool stacked: width < scaled(600) || height > width * 1.1
    function focusEntry() { entry.input.forceActiveFocus(); }

    function copy(text, key) {
        chemistry.copyText(text);
        copied = key;
        copiedReset.restart();
    }

    // Laying out a molecule takes a moment, so it waits for a pause in
    // typing, and only redoes it when the substance changes.
    property string shownFormula: ""
    function refreshDetail() {
        const formula = chosen ? chosen.plain : "";
        if (formula === shownFormula)
            return;
        shownFormula = formula;
        detail = formula !== "" ? chemistry.compound(formula) : ({ ok: false });
    }
    onChosenChanged: debounce.restart()
    Component.onCompleted: Qt.callLater(refreshDetail)

    Connections {
        target: translator
        function onChanged() {
            page.shownFormula = "";
            page.refreshDetail();
        }
    }

    Timer {
        id: debounce
        interval: 200
        onTriggered: page.refreshDetail()
    }

    Timer {
        id: copiedReset
        interval: 1200
        onTriggered: page.copied = ""
    }

    Settings {
        category: "chemistry"
        property alias entry: entry.text
        property alias mass: massField.text
    }

    component Card: Rectangle {
        default property alias content: cardColumn.data
        property string title
        Layout.fillWidth: true
        implicitHeight: cardColumn.implicitHeight + page.scaled(20)
        radius: Math.min(10, height * 0.1)
        color: page.mixColors(page.pageColor, page.inkColor, 0.05)
        border.width: 1
        border.color: page.mixColors(page.pageColor, page.inkColor, 0.14)

        Column {
            id: cardColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: page.scaled(12)
            spacing: page.scaled(6)

            Text {
                width: parent.width
                visible: text !== ""
                text: parent.parent.title
                color: page.mixColors(page.pageColor, page.inkColor, 0.55)
                font.family: "iA Writer Mono S"
                font.pixelSize: page.scaled(12)
            }
        }
    }

    component Chip: Rectangle {
        property string label
        property bool active: false
        signal clicked()
        width: chipText.implicitWidth + page.scaled(18)
        height: page.scaled(28)
        radius: height / 2
        color: active ? page.mixColors(page.pageColor, page.accentColor, 0.25)
                      : page.mixColors(page.pageColor, page.inkColor, chipHit.containsMouse ? 0.13 : 0.07)
        border.width: 1
        border.color: active ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.18)
        Accessible.role: Accessible.Button
        Accessible.name: label

        Text {
            id: chipText
            anchors.centerIn: parent
            text: parent.label
            color: page.inkColor
            font.family: "iA Writer Mono S"
            font.pixelSize: page.scaled(12)
        }
        MouseArea {
            id: chipHit
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
        }
    }

    GridLayout {
        anchors.fill: parent
        columns: page.stacked ? 1 : 2
        columnSpacing: page.scaled(14)
        rowSpacing: page.scaled(12)

        Flickable {
            id: sideScroll
            readonly property bool scrolls: contentHeight > height + 1
            Layout.preferredWidth: page.stacked ? -1 : Math.max(page.scaled(300), page.width * 0.38)
            Layout.maximumWidth: page.stacked ? Number.POSITIVE_INFINITY : page.scaled(440)
            Layout.fillWidth: page.stacked
            Layout.fillHeight: !page.stacked
            Layout.preferredHeight: page.stacked ? Math.min(side.implicitHeight, page.height * 0.55) : -1
            contentHeight: side.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                policy: sideScroll.scrolls ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                contentItem: Rectangle {
                    implicitWidth: page.scaled(4)
                    radius: width / 2
                    color: page.mixColors(page.pageColor, page.inkColor, parent.pressed ? 0.5 : 0.3)
                }
                background: null
            }

            ColumnLayout {
                id: side
                width: parent.width - (sideScroll.scrolls ? page.scaled(12) : 0)
                spacing: page.scaled(10)

                ExpressionField {
                    id: entry
                    Layout.fillWidth: true
                    label: qsTr("Formula or reaction")
                    text: "CH4 + O2 = CO2 + H2O"
                    placeholder: "Fe + O2 = Fe2O3"
                    error: page.analysis.ok || text.trim() === "" ? "" : (page.analysis.error || "")
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    accentColor: page.accentColor
                    fontPixelSize: page.scaled(16)
                    onTextChanged: page.selected = 0
                    Keys.onEscapePressed: text = ""
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: page.scaled(6)
                    Repeater {
                        model: ["H2O", "C6H12O6 + O2 = CO2 + H2O", "Fe + O2 = Fe2O3", "C8H18 + O2 = CO2 + H2O",
                                "KMnO4 + HCl = KCl + MnCl2 + H2O + Cl2", "Cu + Ag^+ = Cu^2+ + Ag",
                                "CuSO4·5H2O", "C9H8O4"]
                        Chip {
                            label: modelData
                            onClicked: entry.text = modelData
                        }
                    }
                }

                Card {
                    visible: page.isReaction && page.analysis.ok
                    title: qsTr("Balanced")

                    Text {
                        width: parent.width
                        text: page.copied === "equation" ? qsTr("Copied") : (page.analysis.equation || "")
                        wrapMode: Text.Wrap
                        color: page.copied === "equation" ? page.accentColor : page.inkColor
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(18)
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.copy(page.analysis.equation, "equation")
                        }
                    }
                }

                Card {
                    visible: page.speciesList.length > 1
                    title: qsTr("Substances: click one to see it")

                    Flow {
                        width: parent.width
                        spacing: page.scaled(6)
                        Repeater {
                            model: page.speciesList
                            Chip {
                                label: (modelData.coefficient > 1 ? modelData.coefficient : "") + modelData.formula
                                active: index === Math.min(page.selected, page.speciesList.length - 1)
                                onClicked: page.selected = index
                            }
                        }
                    }
                }

                Card {
                    visible: page.detail.ok === true
                    title: page.detail.name ? page.detail.formula + " · " + page.detail.name : (page.detail.formula || "")

                    Item {
                        width: parent.width
                        height: massText.implicitHeight
                        Text {
                            anchors.left: parent.left
                            anchors.baseline: massText.baseline
                            text: page.copied === "mass" ? qsTr("Copied") : qsTr("Molar mass")
                            color: page.copied === "mass" ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.6)
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(12)
                        }
                        Text {
                            id: massText
                            anchors.right: parent.right
                            text: (page.detail.molarMassText || "") + " g/mol"
                            color: page.inkColor
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(19)
                            font.bold: true
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.copy(String(page.detail.molarMass), "mass")
                        }
                    }

                    Repeater {
                        model: page.detail.composition || []
                        Item {
                            width: parent.width
                            height: page.scaled(22)
                            Rectangle {
                                id: dot
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                width: page.scaled(10)
                                height: width
                                radius: width / 2
                                color: modelData.color
                            }
                            Text {
                                anchors.left: dot.right
                                anchors.leftMargin: page.scaled(8)
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.symbol + " × " + modelData.count
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(13)
                            }
                            // A bar for the share of the mass.
                            Rectangle {
                                anchors.right: percent.left
                                anchors.rightMargin: page.scaled(8)
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width * 0.32
                                height: page.scaled(6)
                                radius: height / 2
                                color: page.mixColors(page.pageColor, page.inkColor, 0.1)
                                Rectangle {
                                    width: parent.width * Math.min(1, parseFloat(String(modelData.percentText).replace(/,/g, "")) / 100)
                                    height: parent.height
                                    radius: height / 2
                                    color: modelData.color
                                }
                            }
                            Text {
                                id: percent
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                width: page.scaled(64)
                                horizontalAlignment: Text.AlignRight
                                text: modelData.percentText + " %"
                                color: page.mixColors(page.pageColor, page.inkColor, 0.7)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(12)
                            }
                        }
                    }
                }

                Card {
                    visible: page.isReaction && page.analysis.ok
                    title: qsTr("How much reacts")

                    Item {
                        width: parent.width
                        height: massField.implicitHeight
                        ExpressionField {
                            id: massField
                            width: parent.width
                            label: qsTr("Mass of %1, g").arg(page.chosen ? page.chosen.formula : "")
                            text: "100"
                            placeholder: "100"
                            pageColor: page.pageColor
                            inkColor: page.inkColor
                            accentColor: page.accentColor
                            fontPixelSize: page.scaled(15)
                        }
                    }

                    Repeater {
                        model: page.amounts.ok ? page.amounts.rows : []
                        Item {
                            width: parent.width
                            height: page.scaled(24)
                            Text {
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width * 0.34
                                text: (modelData.side === 1 ? "→ " : "") + modelData.formula
                                elide: Text.ElideRight
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(13)
                                font.bold: index === Math.min(page.selected, page.speciesList.length - 1)
                            }
                            Text {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width * 0.64
                                horizontalAlignment: Text.AlignRight
                                text: modelData.massText + " g · " + modelData.molesText + " " + qsTr("mol")
                                color: page.mixColors(page.pageColor, page.inkColor, 0.8)
                                fontSizeMode: Text.HorizontalFit
                                minimumPixelSize: page.scaled(9)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(13)
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Write reactions with = or ->, charges with ^ (SO4^2-, Fe^3+) and hydrates with a dot (CuSO4·5H2O). Typed coefficients are worked out again.")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(11)
                }
            }
        }

        SceneCanvas {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(180)
            scene: page.detail.ok ? page.detail.scene : []
            caption: !page.detail.ok ? ""
                : page.detail.structure === "approximate"
                  ? qsTr("%1 — the bonds are a guess from the formula").arg(page.detail.formula)
                  : page.detail.structure === "none"
                    ? qsTr("%1 — too large to draw").arg(page.detail.formula)
                    : page.detail.formula + (page.detail.name ? " · " + page.detail.name : "")
            pageColor: page.pageColor
            inkColor: page.inkColor
            fontPixelSize: page.scaled(12)
        }
    }
}
