import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The Geometry and Physics modes: pick a calculator, type the quantities
// you know, and read the rest, with a 3D picture of what it describes. A
// formula such as F = m·a solves for whichever quantity is marked ◉; a
// shape works out its area, volume and the like from its dimensions.
Item {
    id: page

    property string field: "physics"
    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1

    property string calculatorId: ""
    property string unknown: ""
    // Typed values of the calculator showing, by quantity id.
    property var texts: ({})
    // Typed values of every calculator used, kept between launches.
    property string savedJson: "{}"
    // Bumped to rebuild the input fields after the values change under them.
    property int revision: 0
    property string copied: ""
    // The calculator browser: shown in place of the inputs while picking.
    property bool browsing: false
    property string groupFilter: ""
    property int highlighted: 0
    // The last few calculators used, newest first, kept between launches.
    property string recentJson: "[]"

    // Names come from C++, so they are asked for again in a new language.
    readonly property var calculatorList: (translator.language, sciences.calculators(field))
    readonly property var calculator: (translator.language, calculatorId !== "" ? sciences.calculator(calculatorId) : ({}))
    property var result: ({ ok: false, errors: {}, outputs: [], numbers: {} })

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }
    readonly property bool stacked: width < scaled(600) || height > width * 1.1

    function focusEntry() {
        if (fields.count > 0 && fields.itemAt(0))
            fields.itemAt(0).focusInput();
    }

    function saved() {
        try { return JSON.parse(savedJson) || {}; } catch (e) { return {}; }
    }

    function store() {
        const all = saved();
        all[calculatorId] = { texts: texts, unknown: unknown };
        savedJson = JSON.stringify(all);
    }

    function open(id) {
        const info = sciences.calculator(id);
        if (!info.id)
            return;
        const memory = saved()[id] || {};
        const values = {};
        for (const variable of info.variables)
            values[variable.id] = memory.texts && memory.texts[variable.id] !== undefined
                ? memory.texts[variable.id] : variable.text;
        // Values first: the fields are rebuilt as soon as the id changes,
        // and they read the values when they are made.
        browsing = false;
        texts = values;
        unknown = info.solvable ? (memory.unknown || info.unknown) : "";
        calculatorId = id;
        revision++;
        recalculate();
        remember(id);
    }

    readonly property var recent: {
        try { return JSON.parse(recentJson) || []; } catch (e) { return []; }
    }
    function remember(id) {
        const list = recent.filter(item => item !== id);
        list.unshift(id);
        recentJson = JSON.stringify(list.slice(0, 6));
    }
    function nameOf(id) {
        for (const item of calculatorList) {
            if (item.id === id)
                return item.name;
        }
        return "";
    }

    function indexOfCurrent() {
        for (let i = 0; i < calculatorList.length; ++i) {
            if (calculatorList[i].id === calculatorId)
                return i;
        }
        return 0;
    }
    function step(delta) {
        const count = calculatorList.length;
        open(calculatorList[(indexOfCurrent() + delta + count) % count].id);
    }

    readonly property var groups: {
        const list = [];
        for (const item of calculatorList) {
            if (list.indexOf(item.group) < 0)
                list.push(item.group);
        }
        return list;
    }
    readonly property var filtered: {
        const words = searchField.text.trim().toLowerCase().split(/\s+/).filter(w => w !== "");
        return calculatorList.filter(function(item) {
            if (groupFilter !== "" && item.group !== groupFilter && words.length === 0)
                return false;
            const haystack = (item.name + " " + item.group + " " + item.formula + " " + item.search).toLowerCase();
            return words.every(w => haystack.indexOf(w) >= 0);
        });
    }
    onFilteredChanged: highlighted = 0

    function browse() {
        browsing = true;
        searchField.text = "";
        // Open on the group of the calculator showing, with it lit.
        groupFilter = calculator.group || "";
        sideScroll.contentY = 0;
        Qt.callLater(function() {
            highlighted = Math.max(0, filtered.findIndex(item => item.id === calculatorId));
            searchField.input.forceActiveFocus();
        });
    }
    function pick(id) {
        browsing = false;
        open(id);
        Qt.callLater(focusEntry);
    }

    function setText(id, text) {
        const next = Object.assign({}, texts);
        next[id] = text;
        texts = next;
        debounce.restart();
    }

    // The value just worked out stays in its field, so switching to solve
    // for another quantity keeps the numbers consistent.
    function solveFor(id) {
        if (id === unknown)
            return;
        if (result.ok && result.plain !== undefined)
            setText(unknown, result.plain);
        unknown = id;
        revision++;
        recalculate();
    }

    function recalculate() {
        if (calculatorId === "")
            return;
        result = sciences.solve(calculatorId, texts, unknown);
        store();
    }

    function copy(text, key) {
        if (text === undefined || text === "")
            return;
        sciences.copyText(text);
        copied = key;
        copiedReset.restart();
    }

    Settings {
        category: page.field
        property alias calculator: page.calculatorId
        property alias values: page.savedJson
        property alias recent: page.recentJson
    }

    // Only for the mode showing: the Geometry and Physics pages both exist.
    Shortcut {
        sequences: ["Ctrl+F", "Ctrl+K"]
        enabled: page.visible
        onActivated: page.browsing ? (page.browsing = false) : page.browse()
    }
    Shortcut {
        sequences: ["Alt+Down", "Ctrl+PgDown"]
        enabled: page.visible
        onActivated: page.step(1)
    }
    Shortcut {
        sequences: ["Alt+Up", "Ctrl+PgUp"]
        enabled: page.visible
        onActivated: page.step(-1)
    }

    Component.onCompleted: Qt.callLater(function() {
        open(calculatorId !== "" ? calculatorId : calculatorList[0].id);
    })

    Connections {
        target: translator
        function onChanged() { page.recalculate(); }
    }

    Timer {
        id: debounce
        interval: 120
        onTriggered: page.recalculate()
    }

    Timer {
        id: copiedReset
        interval: 1200
        onTriggered: page.copied = ""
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

    GridLayout {
        anchors.fill: parent
        columns: page.stacked ? 1 : 2
        columnSpacing: page.scaled(14)
        rowSpacing: page.scaled(12)

        Flickable {
            id: sideScroll
            readonly property bool scrolls: contentHeight > height + 1
            Layout.preferredWidth: page.stacked ? -1 : Math.max(page.scaled(290), page.width * 0.36)
            Layout.maximumWidth: page.stacked ? Number.POSITIVE_INFINITY : page.scaled(420)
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

                // ‹ Group · Calculator ▾ ›: steps through the calculators,
                // or opens the browser to search and pick one.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: page.scaled(6)

                    Repeater {
                        model: [{ label: "‹", delta: -1, tip: qsTr("Previous calculator (Alt+↑)") }]
                        delegate: stepButton
                    }

                    Rectangle {
                        id: current
                        objectName: "calculatorPicker"
                        Layout.fillWidth: true
                        Layout.preferredHeight: page.scaled(46)
                        radius: Math.min(8, height * 0.2)
                        color: page.mixColors(page.pageColor, page.inkColor,
                                              page.browsing ? 0.14 : (currentHit.containsMouse ? 0.1 : 0.06))
                        border.width: page.browsing ? 2 : 1
                        border.color: page.browsing ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.18)
                        Accessible.role: Accessible.ButtonDropDown
                        Accessible.name: qsTr("Choose a calculator (Ctrl+F)")

                        Column {
                            anchors.left: parent.left
                            anchors.right: chevron.left
                            anchors.leftMargin: page.scaled(12)
                            anchors.verticalCenter: parent.verticalCenter
                            Text {
                                width: parent.width
                                text: page.calculator.group || ""
                                elide: Text.ElideRight
                                color: page.accentColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(10)
                            }
                            Text {
                                width: parent.width
                                text: page.calculator.name || ""
                                elide: Text.ElideRight
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(15)
                                font.bold: true
                            }
                        }
                        Text {
                            id: chevron
                            anchors.right: parent.right
                            anchors.rightMargin: page.scaled(12)
                            anchors.verticalCenter: parent.verticalCenter
                            text: page.browsing ? "✕" : "⌕"
                            color: page.mixColors(page.pageColor, page.inkColor, 0.6)
                            font.pixelSize: page.scaled(16)
                        }
                        MouseArea {
                            id: currentHit
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.browsing ? (page.browsing = false) : page.browse()
                        }
                    }

                    Repeater {
                        model: [{ label: "›", delta: 1, tip: qsTr("Next calculator (Alt+↓)") }]
                        delegate: stepButton
                    }

                    Component {
                        id: stepButton
                        Rectangle {
                            required property var modelData
                            Layout.preferredWidth: page.scaled(34)
                            Layout.preferredHeight: page.scaled(46)
                            radius: Math.min(8, height * 0.2)
                            color: page.mixColors(page.pageColor, page.inkColor, stepHit.pressed ? 0.18 : (stepHit.containsMouse ? 0.11 : 0.06))
                            border.width: 1
                            border.color: page.mixColors(page.pageColor, page.inkColor, 0.18)
                            Accessible.role: Accessible.Button
                            Accessible.name: modelData.tip
                            Text {
                                anchors.centerIn: parent
                                text: parent.modelData.label
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(22)
                            }
                            MouseArea {
                                id: stepHit
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.step(parent.modelData.delta)
                            }
                        }
                    }
                }

                // The calculators used last, one click away.
                Flow {
                    Layout.fillWidth: true
                    visible: !page.browsing && page.recent.length > 1
                    spacing: page.scaled(6)
                    Repeater {
                        model: page.recent.filter(id => id !== page.calculatorId && page.nameOf(id) !== "").slice(0, 4)
                        Rectangle {
                            width: recentText.implicitWidth + page.scaled(16)
                            height: page.scaled(24)
                            radius: height / 2
                            color: page.mixColors(page.pageColor, page.inkColor, recentHit.containsMouse ? 0.13 : 0.06)
                            border.width: 1
                            border.color: page.mixColors(page.pageColor, page.inkColor, 0.16)
                            Accessible.role: Accessible.Button
                            Accessible.name: recentText.text
                            Text {
                                id: recentText
                                anchors.centerIn: parent
                                text: "↺ " + page.nameOf(modelData)
                                color: page.mixColors(page.pageColor, page.inkColor, 0.75)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(11)
                            }
                            MouseArea {
                                id: recentHit
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.open(modelData)
                            }
                        }
                    }
                }

                // ---- The browser ----
                ExpressionField {
                    id: searchField
                    visible: page.browsing
                    Layout.fillWidth: true
                    placeholder: qsTr("Search: ohm, pressure…")
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    accentColor: page.accentColor
                    fontPixelSize: page.scaled(15)
                    onAccepted: {
                        if (page.filtered.length > 0)
                            page.pick(page.filtered[Math.min(page.highlighted, page.filtered.length - 1)].id);
                    }
                    Keys.onEscapePressed: page.browsing = false
                    Keys.onDownPressed: page.highlighted = Math.min(page.filtered.length - 1, page.highlighted + 1)
                    Keys.onUpPressed: page.highlighted = Math.max(0, page.highlighted - 1)
                }

                Flow {
                    Layout.fillWidth: true
                    visible: page.browsing && searchField.text.trim() === ""
                    spacing: page.scaled(6)
                    Repeater {
                        model: [""].concat(page.groups)
                        Rectangle {
                            readonly property bool active: modelData === page.groupFilter
                            width: groupText.implicitWidth + page.scaled(16)
                            height: page.scaled(26)
                            radius: height / 2
                            color: active ? page.mixColors(page.pageColor, page.accentColor, 0.28)
                                          : page.mixColors(page.pageColor, page.inkColor, groupHit.containsMouse ? 0.13 : 0.06)
                            border.width: 1
                            border.color: active ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.16)
                            Accessible.role: Accessible.Button
                            Accessible.name: groupText.text
                            Text {
                                id: groupText
                                anchors.centerIn: parent
                                text: modelData === "" ? qsTr("All") : modelData
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(11)
                            }
                            MouseArea {
                                id: groupHit
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.groupFilter = modelData
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: page.browsing && page.filtered.length === 0
                    text: qsTr("Nothing found")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.5)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(13)
                }

                Repeater {
                    model: page.browsing ? page.filtered : []

                    Column {
                        id: choice
                        required property var modelData
                        required property int index
                        readonly property bool heads: index === 0 || page.filtered[index - 1].group !== modelData.group
                        Layout.fillWidth: true
                        spacing: page.scaled(2)

                        Text {
                            visible: choice.heads
                            topPadding: choice.index === 0 ? 0 : page.scaled(8)
                            text: choice.modelData.group
                            color: page.accentColor
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(11)
                            font.bold: true
                        }
                        Rectangle {
                            readonly property bool lit: choice.index === page.highlighted
                            readonly property bool chosen: choice.modelData.id === page.calculatorId
                            width: parent.width
                            height: page.scaled(36)
                            radius: 6
                            color: lit ? page.mixColors(page.pageColor, page.accentColor, 0.22)
                                       : (choiceHit.containsMouse ? page.mixColors(page.pageColor, page.inkColor, 0.08) : "transparent")
                            border.width: chosen ? 1 : 0
                            border.color: page.accentColor
                            Accessible.role: Accessible.ListItem
                            Accessible.name: choice.modelData.name

                            Text {
                                id: choiceName
                                anchors.left: parent.left
                                anchors.leftMargin: page.scaled(10)
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width * 0.55
                                text: choice.modelData.name
                                elide: Text.ElideRight
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(13)
                                font.bold: parent.chosen
                            }
                            Text {
                                anchors.left: choiceName.right
                                anchors.right: parent.right
                                anchors.rightMargin: page.scaled(10)
                                anchors.verticalCenter: parent.verticalCenter
                                horizontalAlignment: Text.AlignRight
                                text: choice.modelData.formula
                                elide: Text.ElideLeft
                                color: page.mixColors(page.pageColor, page.inkColor, 0.5)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(11)
                            }
                            MouseArea {
                                id: choiceHit
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.pick(choice.modelData.id)
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: !page.browsing
                    text: page.calculator.formula || ""
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    color: page.inkColor
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(19)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: page.scaled(11)
                    topPadding: page.scaled(4)
                    bottomPadding: page.scaled(4)
                }

                Text {
                    Layout.fillWidth: true
                    visible: !page.browsing && page.calculator.solvable === true
                    text: qsTr("◉ marks what is worked out. Click ○ to solve for another quantity.")
                    wrapMode: Text.Wrap
                    color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(11)
                }

                Repeater {
                    id: fields
                    model: page.revision >= 0 && page.calculator.variables ? page.calculator.variables : []

                    RowLayout {
                        id: row
                        required property var modelData
                        readonly property bool isUnknown: modelData.id === page.unknown
                        readonly property string label: modelData.symbol + " · " + modelData.name
                            + (modelData.unit !== "" ? ", " + modelData.unit : "")
                        Layout.fillWidth: true
                        visible: !page.browsing
                        spacing: page.scaled(8)

                        function focusInput() {
                            if (!isUnknown)
                                input.input.forceActiveFocus();
                        }

                        Rectangle {
                            visible: page.calculator.solvable === true
                            Layout.alignment: Qt.AlignBottom
                            Layout.bottomMargin: page.scaled(8)
                            Layout.preferredWidth: page.scaled(22)
                            Layout.preferredHeight: page.scaled(22)
                            radius: width / 2
                            color: row.isUnknown ? page.accentColor : "transparent"
                            border.width: 2
                            border.color: row.isUnknown ? page.accentColor
                                : page.mixColors(page.pageColor, page.inkColor, solveHit.containsMouse ? 0.6 : 0.3)
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: qsTr("Solve for %1").arg(row.modelData.name)
                            Accessible.checked: row.isUnknown

                            Rectangle {
                                anchors.centerIn: parent
                                visible: row.isUnknown
                                width: parent.width * 0.4
                                height: width
                                radius: width / 2
                                color: page.pageColor
                            }
                            MouseArea {
                                id: solveHit
                                anchors.fill: parent
                                anchors.margins: -page.scaled(4)
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.solveFor(row.modelData.id)
                            }
                        }

                        ExpressionField {
                            id: input
                            visible: !row.isUnknown
                            Layout.fillWidth: true
                            label: row.label
                            placeholder: row.modelData.text
                            error: page.result.errors && page.result.errors[row.modelData.id] !== undefined
                                ? page.result.errors[row.modelData.id] : ""
                            pageColor: page.pageColor
                            inkColor: page.inkColor
                            accentColor: page.accentColor
                            fontPixelSize: page.scaled(15)
                            Component.onCompleted: text = page.texts[row.modelData.id] !== undefined
                                ? page.texts[row.modelData.id] : row.modelData.text
                            onTextChanged: if (text !== page.texts[row.modelData.id]) page.setText(row.modelData.id, text)
                            onAccepted: page.recalculate()
                        }

                        // The quantity being solved for: its answer, which
                        // copies when clicked.
                        Column {
                            visible: row.isUnknown
                            Layout.fillWidth: true
                            spacing: 4

                            Text {
                                text: row.label
                                color: page.accentColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: Math.round(page.scaled(15) * 0.72)
                            }
                            Rectangle {
                                width: parent.width
                                height: Math.round(page.scaled(15) * 2.2)
                                radius: Math.min(8, height * 0.2)
                                color: page.mixColors(page.pageColor, page.accentColor, answerHit.containsMouse ? 0.24 : 0.16)
                                border.width: 1
                                border.color: page.mixColors(page.pageColor, page.accentColor, 0.6)

                                Text {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    verticalAlignment: Text.AlignVCenter
                                    text: page.copied === "answer" ? qsTr("Copied")
                                        : (page.result.ok ? page.result.text + (row.modelData.unit !== "" ? " " + row.modelData.unit : "")
                                                          : "—")
                                    color: page.inkColor
                                    fontSizeMode: Text.HorizontalFit
                                    minimumPixelSize: page.scaled(10)
                                    font.family: "iA Writer Mono S"
                                    font.pixelSize: page.scaled(17)
                                    font.bold: true
                                }
                                MouseArea {
                                    id: answerHit
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: page.copy(page.result.plain, "answer")
                                }
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: !page.browsing && !page.result.ok && (page.result.error || "") !== ""
                    text: page.result.error || ""
                    wrapMode: Text.Wrap
                    color: "#e06c75"
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(12)
                }

                Card {
                    visible: !page.browsing && page.result.outputs !== undefined && page.result.outputs.length > 0
                    title: page.calculator.solvable ? qsTr("Also") : qsTr("Results")

                    Repeater {
                        model: page.result.outputs || []

                        Rectangle {
                            id: outputRow
                            required property var modelData
                            required property int index
                            width: parent.width
                            height: Math.max(valueText.implicitHeight, nameText.implicitHeight) + page.scaled(10)
                            radius: 6
                            color: outputHit.containsMouse ? page.mixColors(page.pageColor, page.inkColor, 0.08) : "transparent"

                            Text {
                                id: nameText
                                anchors.left: parent.left
                                anchors.leftMargin: page.scaled(4)
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width * 0.5
                                text: page.copied === "output" + outputRow.index ? qsTr("Copied")
                                    : outputRow.modelData.symbol + " · " + outputRow.modelData.name
                                wrapMode: Text.Wrap
                                color: page.copied === "output" + outputRow.index ? page.accentColor
                                    : page.mixColors(page.pageColor, page.inkColor, 0.6)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(12)
                            }
                            Text {
                                id: valueText
                                anchors.right: parent.right
                                anchors.rightMargin: page.scaled(4)
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width * 0.48
                                horizontalAlignment: Text.AlignRight
                                text: outputRow.modelData.text + (outputRow.modelData.unit === "" ? ""
                                    : (outputRow.modelData.unit === "²" || outputRow.modelData.unit === "³"
                                       || outputRow.modelData.unit === "°" ? "" : " ") + outputRow.modelData.unit)
                                color: page.inkColor
                                fontSizeMode: Text.HorizontalFit
                                minimumPixelSize: page.scaled(10)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(16)
                            }
                            MouseArea {
                                id: outputHit
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.copy(outputRow.modelData.plain, "output" + outputRow.index)
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: !page.browsing
                    wrapMode: Text.Wrap
                    text: page.field === "geometry"
                        ? qsTr("Lengths are in any one unit; areas and volumes come out in its square and cube. Values can be sums, like 2*pi or sqrt(2). Click a result to copy it.")
                        : qsTr("Values are in SI units and can be sums, like 0.8*299792458 or 5.5*10^(-7). Angles are in degrees. Click a result to copy it.")
                    // A reminder of the keys, under the hint.
                    + "\n" + qsTr("Ctrl+F: find a calculator · Alt+↑/↓: previous or next")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(11)
                }
            }
        }

        SceneCanvas {
            id: canvas
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(180)
            animated: page.calculator.animated === true
            scene: page.calculatorId !== ""
                ? sciences.scene(page.calculatorId, page.result.numbers || {}, phase, String(page.accentColor))
                : []
            caption: page.calculator.name || ""
            pageColor: page.pageColor
            inkColor: page.inkColor
            fontPixelSize: page.scaled(12)
        }
    }
}
