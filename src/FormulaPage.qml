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
    // The unit each quantity is typed in, by id; SI when missing.
    property var units: ({})
    // The right-hand side: "3d", or "graph" of the answer against `along`.
    property string view: "3d"
    property string along: ""
    property bool showSteps: false
    property bool showConstants: false
    // The field a constant goes into: the one typed in last.
    property var lastField: null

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
        all[calculatorId] = { texts: texts, unknown: unknown, units: units, along: along };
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
        lastField = null;
        texts = values;
        units = memory.units || {};
        unknown = info.solvable ? (memory.unknown || info.unknown) : "";
        along = memory.along || "";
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
        result = sciences.solve(calculatorId, texts, unknown, units);
        store();
    }

    // Changing a unit keeps the quantity: 25 m/s becomes 90 km/h.
    function setUnit(id, choice, unit) {
        const next = Object.assign({}, units);
        next[id] = choice;
        if (id !== unknown && result.numbers && result.numbers[id] !== undefined)
            setText(id, sciences.inUnit(result.numbers[id], unit, choice));
        units = next;
        revision++;
        recalculate();
    }
    function unitOf(variable) {
        const choice = units[variable.id];
        return choice !== undefined && choice !== "" ? choice : variable.unit;
    }

    // The quantity along the graph's x axis: the one picked, or the first
    // that isn't the answer.
    readonly property string graphAlong: {
        const vars = calculator.variables || [];
        for (const v of vars) {
            if (v.id === along && v.id !== unknown)
                return v.id;
        }
        for (const v of vars) {
            if (v.id !== unknown)
                return v.id;
        }
        return "";
    }
    readonly property var graphInfo: view === "graph" && calculatorId !== "" && graphAlong !== ""
        ? sciences.graph(calculatorId, result.numbers || {}, unknown, graphAlong) : ({ ok: false })

    function insertConstant(value) {
        if (!lastField && fields.count > 0) {
            for (let i = 0; i < fields.count; ++i) {
                const item = fields.itemAt(i);
                if (item && !item.isUnknown) {
                    lastField = item.field;
                    break;
                }
            }
        }
        if (lastField)
            lastField.insert(value);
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
        property alias view: page.view
        property alias steps: page.showSteps
        property alias constants: page.showConstants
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

    // The unit a quantity is typed in, when it can be more than one.
    component UnitBox: ComboBox {
        property var variable: ({})
        readonly property var choices: variable.unit !== undefined ? sciences.unitChoices(variable.unit) : []
        visible: choices.length > 1
        Layout.preferredWidth: page.scaled(92)
        Layout.preferredHeight: Math.round(page.scaled(15) * 2.2)
        Layout.alignment: Qt.AlignBottom
        topInset: 0
        bottomInset: 0
        model: choices
        currentIndex: Math.max(0, choices.indexOf(page.unitOf(variable)))
        font.family: "iA Writer Mono S"
        font.pixelSize: page.scaled(12)
        Accessible.name: qsTr("Unit")
        onActivated: function(index) { page.setUnit(variable.id, choices[index], variable.unit); }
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
                        model: page.recent.filter(id => id !== page.calculatorId && page.nameOf(id) !== "").slice(0, 3)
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
                        readonly property bool hasUnits: sciences.unitChoices(modelData.unit).length > 1
                        // The unit is in the name unless a picker shows it.
                        readonly property string label: modelData.symbol + " · " + modelData.name
                            + (modelData.unit !== "" && !hasUnits ? ", " + modelData.unit : "")
                        property alias field: input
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
                            Connections {
                                target: input.input
                                function onActiveFocusChanged() {
                                    if (input.input.activeFocus)
                                        page.lastField = input;
                                }
                            }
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
                                        : (page.result.ok ? page.result.text
                                                            + (!row.hasUnits && (page.result.unit || "") !== "" ? " " + page.result.unit : "")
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

                        UnitBox {
                            variable: row.modelData
                            Layout.bottomMargin: input.error !== "" && !row.isUnknown ? page.scaled(14) : 0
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

                // Show steps · Constants: two toggles, like Symbolab's.
                Flow {
                    Layout.fillWidth: true
                    visible: !page.browsing
                    spacing: page.scaled(6)

                    Repeater {
                        model: [
                            { key: "steps", label: qsTr("Show steps"), shown: true },
                            { key: "constants", label: qsTr("Constants"), shown: page.field !== "geometry" }
                        ]
                        Rectangle {
                            readonly property bool on: modelData.key === "steps" ? page.showSteps : page.showConstants
                            visible: modelData.shown
                            width: toggleText.implicitWidth + page.scaled(18)
                            height: page.scaled(28)
                            radius: height / 2
                            color: on ? page.mixColors(page.pageColor, page.accentColor, 0.25)
                                      : page.mixColors(page.pageColor, page.inkColor, toggleHit.containsMouse ? 0.13 : 0.06)
                            border.width: 1
                            border.color: on ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.18)
                            Accessible.role: Accessible.CheckBox
                            Accessible.name: modelData.label
                            Accessible.checked: on
                            Text {
                                id: toggleText
                                anchors.centerIn: parent
                                text: (parent.on ? "▾ " : "▸ ") + modelData.label
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(12)
                            }
                            MouseArea {
                                id: toggleHit
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (modelData.key === "steps")
                                        page.showSteps = !page.showSteps;
                                    else
                                        page.showConstants = !page.showConstants;
                                }
                            }
                        }
                    }
                }

                // Constants to put into the field typed in last.
                Card {
                    visible: !page.browsing && page.showConstants && page.field !== "geometry"
                    title: qsTr("Click one to put it in the field you typed in last")

                    Flow {
                        width: parent.width
                        spacing: page.scaled(6)
                        Repeater {
                            model: page.showConstants ? (translator.language, sciences.constants()) : []
                            Rectangle {
                                width: constantText.implicitWidth + page.scaled(16)
                                height: page.scaled(26)
                                radius: height / 2
                                color: page.mixColors(page.pageColor, page.inkColor, constantHit.containsMouse ? 0.14 : 0.06)
                                border.width: 1
                                border.color: page.mixColors(page.pageColor, page.inkColor, 0.16)
                                Accessible.role: Accessible.Button
                                Accessible.name: modelData.name
                                Text {
                                    id: constantText
                                    anchors.centerIn: parent
                                    text: modelData.symbol
                                    color: page.inkColor
                                    font.family: "iA Writer Mono S"
                                    font.pixelSize: page.scaled(12)
                                    font.bold: true
                                }
                                MouseArea {
                                    id: constantHit
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: page.insertConstant(modelData.value)
                                    ToolTip.visible: containsMouse
                                    ToolTip.delay: 300
                                    ToolTip.text: modelData.name + "\n" + modelData.symbol + " = " + modelData.text
                                                  + (modelData.unit !== "" ? " " + modelData.unit : "")
                                }
                            }
                        }
                    }
                }

                // The working, step by step.
                Card {
                    visible: !page.browsing && page.showSteps && page.calculator.solvable === true
                             && (page.result.steps || []).length > 0
                    title: qsTr("Steps")

                    Repeater {
                        model: page.result.steps || []
                        Column {
                            width: parent.width
                            spacing: 2
                            Text {
                                width: parent.width
                                text: (index + 1) + ". " + modelData.label
                                color: page.mixColors(page.pageColor, page.inkColor, 0.55)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(11)
                            }
                            Text {
                                width: parent.width
                                text: modelData.text
                                wrapMode: Text.Wrap
                                color: index === (page.result.steps.length - 1) ? page.accentColor : page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(14)
                                font.bold: index === (page.result.steps.length - 1)
                                bottomPadding: page.scaled(4)
                            }
                        }
                    }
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
                            readonly property bool working: page.showSteps && (modelData.working || "") !== ""
                            width: parent.width
                            height: Math.max(valueText.implicitHeight, nameText.implicitHeight) + page.scaled(10)
                                    + (working ? workingText.implicitHeight + page.scaled(2) : 0)
                            radius: 6
                            color: outputHit.containsMouse ? page.mixColors(page.pageColor, page.inkColor, 0.08) : "transparent"

                            Item {
                                id: line
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                height: Math.max(valueText.implicitHeight, nameText.implicitHeight) + page.scaled(10)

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
                                        : (outputRow.modelData.unit === "°" || outputRow.modelData.unit === "%" ? "" : " ")
                                          + outputRow.modelData.unit)
                                    color: page.inkColor
                                    fontSizeMode: Text.HorizontalFit
                                    minimumPixelSize: page.scaled(10)
                                    font.family: "iA Writer Mono S"
                                    font.pixelSize: page.scaled(16)
                                }
                            }
                            Text {
                                id: workingText
                                visible: outputRow.working
                                anchors.top: line.bottom
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.leftMargin: page.scaled(4)
                                anchors.rightMargin: page.scaled(4)
                                text: outputRow.modelData.working || ""
                                wrapMode: Text.Wrap
                                color: page.mixColors(page.pageColor, page.accentColor, 0.8)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(11)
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
                    text: (page.field === "geometry"
                        ? qsTr("Lengths are in any one unit; areas and volumes come out in its square and cube. Values can be sums, like 2*pi or sqrt(2). Click a result to copy it.")
                        : qsTr("Pick a unit beside each value, or type sums like 0.8*299792458 or 5.5*10^(-7). Angles are in degrees. Click a result to copy it."))
                    // A reminder of the keys, under the hint.
                    + "\n" + qsTr("Ctrl+F: find a calculator · Alt+↑/↓: previous or next")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.45)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(11)
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(200)
            spacing: page.scaled(8)

            // 3D picture or graph; on the graph, what goes along x.
            RowLayout {
                Layout.fillWidth: true
                spacing: page.scaled(6)

                Repeater {
                    model: [{ key: "3d", label: qsTr("3D") }, { key: "graph", label: qsTr("Graph") }]
                    Rectangle {
                        readonly property bool on: page.view === modelData.key
                        Layout.preferredWidth: viewText.implicitWidth + page.scaled(22)
                        Layout.preferredHeight: page.scaled(28)
                        radius: Math.min(8, height * 0.3)
                        color: on ? page.mixColors(page.pageColor, page.inkColor, 0.14)
                                  : page.mixColors(page.pageColor, page.inkColor, viewHit.containsMouse ? 0.08 : 0.03)
                        border.width: 1
                        border.color: on ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.16)
                        Accessible.role: Accessible.PageTab
                        Accessible.name: modelData.label
                        Text {
                            id: viewText
                            anchors.centerIn: parent
                            text: modelData.label
                            color: page.inkColor
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(12)
                            font.bold: parent.on
                        }
                        MouseArea {
                            id: viewHit
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.view = modelData.key
                        }
                    }
                }

                Item { Layout.preferredWidth: page.scaled(8) }

                Text {
                    visible: page.view === "graph"
                    text: qsTr("along x:")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.55)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(12)
                }
                Flow {
                    visible: page.view === "graph"
                    Layout.fillWidth: true
                    spacing: page.scaled(4)
                    Repeater {
                        model: page.view === "graph" ? (page.calculator.variables || []).filter(v => v.id !== page.unknown) : []
                        Rectangle {
                            readonly property bool on: modelData.id === page.graphAlong
                            width: alongText.implicitWidth + page.scaled(14)
                            height: page.scaled(24)
                            radius: height / 2
                            color: on ? page.mixColors(page.pageColor, page.accentColor, 0.28)
                                      : page.mixColors(page.pageColor, page.inkColor, alongHit.containsMouse ? 0.12 : 0.05)
                            border.width: 1
                            border.color: on ? page.accentColor : page.mixColors(page.pageColor, page.inkColor, 0.16)
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: modelData.name
                            Accessible.checked: on
                            Text {
                                id: alongText
                                anchors.centerIn: parent
                                text: modelData.symbol
                                color: page.inkColor
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(12)
                            }
                            MouseArea {
                                id: alongHit
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    page.along = modelData.id;
                                    page.store();
                                }
                            }
                        }
                    }
                }
                Item { Layout.fillWidth: page.view !== "graph" }
            }

            SceneCanvas {
                id: canvas
                visible: page.view === "3d"
                Layout.fillWidth: true
                Layout.fillHeight: true
                animated: page.calculator.animated === true
                scene: visible && page.calculatorId !== ""
                    ? sciences.scene(page.calculatorId, page.result.numbers || {}, phase, String(page.accentColor))
                    : []
                caption: page.calculator.name || ""
                pageColor: page.pageColor
                inkColor: page.inkColor
                fontPixelSize: page.scaled(12)
            }

            Item {
                visible: page.view === "graph"
                Layout.fillWidth: true
                Layout.fillHeight: true

                GraphCanvas {
                    id: plot
                    anchors.fill: parent
                    visible: page.graphInfo.ok === true
                    functions: page.graphInfo.ok ? [page.graphInfo.function] : []
                    colors: [page.accentColor]
                    markers: page.graphInfo.ok ? [{ x: page.graphInfo.x, y: page.graphInfo.y, color: "#e0b36c" }] : []
                    pageColor: page.pageColor
                    inkColor: page.inkColor
                    fontPixelSize: page.scaled(11)
                }
                // Frame the range whenever the curve changes.
                Connections {
                    target: page
                    function onGraphInfoChanged() {
                        if (page.graphInfo.ok)
                            Qt.callLater(() => plot.graph.showRange(page.graphInfo.from, page.graphInfo.to));
                    }
                }

                Text {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: page.scaled(12)
                    visible: page.graphInfo.ok === true
                    text: qsTr("%1 against %2, in SI units").arg(page.graphInfo.yName || "").arg(page.graphInfo.xName || "")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.6)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(12)
                }
                Text {
                    anchors.centerIn: parent
                    width: parent.width * 0.8
                    visible: page.graphInfo.ok !== true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: page.graphInfo.error || qsTr("Nothing to plot yet")
                    color: page.mixColors(page.pageColor, page.inkColor, 0.55)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(13)
                }
            }
        }
    }
}
