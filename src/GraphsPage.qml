import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Graphs of nodes and edges: draw one, pick an algorithm, and watch it run
// step by step. Click empty space to add a node and drag to move it; with
// Connect, click two nodes to join them; double-click a weight to change
// it; with Delete, click a node or an edge to remove it.
Item {
    id: page

    property color pageColor: "#101010"
    property color inkColor: "#eeeeee"
    property color accentColor: "#5584aa"
    property real uiScale: 1

    // Positions run from 0 to 1 across the drawing, so the graph keeps its
    // shape when the window changes size.
    property var nodes: []
    property var edges: []
    property bool directed: false
    property bool weighted: true
    property string tool: "move"
    property int pending: -1
    property string algorithm: "dijkstra"
    property int start: 0
    property int target: -1
    property int stepIndex: 0
    property bool playing: false
    property real speed: 1
    property string savedJson: ""

    readonly property var algorithmList: (translator.language, graphLab.algorithms())
    readonly property var info: {
        for (const item of algorithmList) {
            if (item.id === algorithm)
                return item;
        }
        return algorithmList[0];
    }
    readonly property var result: (translator.language, graphLab.run(algorithm, nodes.length, weightedEdges,
                                                                     directed, start, info.needsTarget ? target : -1))
    readonly property var weightedEdges: weighted ? edges : edges.map(e => ({ a: e.a, b: e.b, w: 1 }))
    readonly property var steps: result.ok ? result.steps : []
    readonly property var step: steps.length > 0 ? steps[Math.min(stepIndex, steps.length - 1)] : null
    readonly property var groupColors: ["#7fc8a9", "#c792ea", "#56c2c9", "#f2a5c0", "#a3be8c", "#d08770",
                                        "#88c0d0", "#e5737f", "#e0b36c", "#6fa8dc"]

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    function scaled(pixels) { return Math.max(1, Math.round(pixels * uiScale)); }
    readonly property bool stacked: width < scaled(640) || height > width * 1.1
    function focusEntry() { board.forceActiveFocus(); }

    // A new run starts at its answer; ▶ plays it from the beginning.
    onResultChanged: {
        playing = false;
        // From the result itself: `steps` may not have caught up yet.
        stepIndex = result.ok ? Math.max(0, result.steps.length - 1) : 0;
        canvas.requestPaint();
        save();
    }
    onStepIndexChanged: canvas.requestPaint()

    // A ComboBox resets itself when its list changes, which ends a binding,
    // so the start and target boxes are set from the page after each change.
    function syncBoxes() {
        startBox.currentIndex = start;
        targetBox.currentIndex = target + 1;
    }
    onStartChanged: Qt.callLater(syncBoxes)
    onTargetChanged: Qt.callLater(syncBoxes)
    onNodesChanged: Qt.callLater(syncBoxes)
    onPendingChanged: canvas.requestPaint()

    function save() {
        savedJson = JSON.stringify({ nodes: nodes, edges: edges, directed: directed, weighted: weighted,
                                     algorithm: algorithm, start: start, target: target });
    }

    function setGraph(newNodes, newEdges, isDirected) {
        pending = -1;
        nodes = newNodes;
        edges = newEdges;
        if (isDirected !== undefined)
            directed = isDirected;
        start = Math.min(start, Math.max(0, nodes.length - 1));
        if (target >= nodes.length)
            target = nodes.length - 1;
    }

    function addNode(x, y) {
        setGraph(nodes.concat([{ x: x, y: y }]), edges);
    }

    function moveNode(index, x, y) {
        const next = nodes.slice();
        next[index] = { x: Math.min(0.97, Math.max(0.03, x)), y: Math.min(0.97, Math.max(0.03, y)) };
        nodes = next;
    }

    function removeNode(index) {
        const kept = edges.filter(e => e.a !== index && e.b !== index)
                          .map(e => ({ a: e.a > index ? e.a - 1 : e.a, b: e.b > index ? e.b - 1 : e.b, w: e.w }));
        const next = nodes.slice();
        next.splice(index, 1);
        if (start > index) start--;
        if (target > index) target--;
        else if (target === index) target = -1;
        setGraph(next, kept);
    }

    function hasEdge(a, b) {
        return edges.some(e => (e.a === a && e.b === b) || (!directed && e.a === b && e.b === a));
    }

    // A new edge starts with a weight from its length on screen, which makes
    // a drawn map behave like a real one.
    function addEdge(a, b) {
        if (a === b || hasEdge(a, b))
            return;
        const dx = (nodes[a].x - nodes[b].x) * canvas.width, dy = (nodes[a].y - nodes[b].y) * canvas.height;
        const w = Math.max(1, Math.round(Math.sqrt(dx * dx + dy * dy) / 40));
        setGraph(nodes, edges.concat([{ a: a, b: b, w: w }]));
    }

    function removeEdge(index) {
        const next = edges.slice();
        next.splice(index, 1);
        setGraph(nodes, next);
    }

    function setWeight(index, text) {
        const value = Number(String(text).replace(",", "."));
        if (!isFinite(value))
            return;
        const next = edges.slice();
        next[index] = { a: next[index].a, b: next[index].b, w: value };
        setGraph(nodes, next);
    }

    // ---- Example graphs ----
    function example(name) {
        if (name === "cities") {
            weighted = true;
            setGraph([{ x: 0.1, y: 0.55 }, { x: 0.3, y: 0.15 }, { x: 0.35, y: 0.6 }, { x: 0.7, y: 0.2 },
                      { x: 0.9, y: 0.6 }, { x: 0.55, y: 0.88 }],
                     [{ a: 0, b: 1, w: 7 }, { a: 0, b: 2, w: 9 }, { a: 0, b: 5, w: 14 }, { a: 1, b: 2, w: 10 },
                      { a: 1, b: 3, w: 15 }, { a: 2, b: 3, w: 11 }, { a: 2, b: 5, w: 2 }, { a: 3, b: 4, w: 6 },
                      { a: 4, b: 5, w: 9 }], false);
            start = 0;
            target = 4;
        } else if (name === "tasks") {
            weighted = false;
            setGraph([{ x: 0.08, y: 0.5 }, { x: 0.3, y: 0.2 }, { x: 0.3, y: 0.8 }, { x: 0.52, y: 0.5 },
                      { x: 0.72, y: 0.2 }, { x: 0.72, y: 0.8 }, { x: 0.92, y: 0.5 }],
                     [{ a: 0, b: 1, w: 1 }, { a: 0, b: 2, w: 1 }, { a: 1, b: 3, w: 1 }, { a: 2, b: 3, w: 1 },
                      { a: 3, b: 4, w: 1 }, { a: 3, b: 5, w: 1 }, { a: 4, b: 6, w: 1 }, { a: 5, b: 6, w: 1 },
                      { a: 1, b: 4, w: 1 }], true);
            start = 0;
            target = 6;
        } else if (name === "tree") {
            weighted = false;
            setGraph([{ x: 0.5, y: 0.1 }, { x: 0.25, y: 0.4 }, { x: 0.75, y: 0.4 }, { x: 0.12, y: 0.75 },
                      { x: 0.38, y: 0.75 }, { x: 0.62, y: 0.75 }, { x: 0.88, y: 0.75 }],
                     [{ a: 0, b: 1, w: 1 }, { a: 0, b: 2, w: 1 }, { a: 1, b: 3, w: 1 }, { a: 1, b: 4, w: 1 },
                      { a: 2, b: 5, w: 1 }, { a: 2, b: 6, w: 1 }], false);
            start = 0;
            target = 6;
        } else if (name === "grid") {
            weighted = true;
            const list = [], links = [];
            for (let r = 0; r < 3; ++r) {
                for (let c = 0; c < 4; ++c)
                    list.push({ x: 0.12 + c * 0.25, y: 0.15 + r * 0.35 });
            }
            for (let r = 0; r < 3; ++r) {
                for (let c = 0; c < 4; ++c) {
                    const i = r * 4 + c;
                    if (c < 3) links.push({ a: i, b: i + 1, w: 1 + (i * 7 + 3) % 9 });
                    if (r < 2) links.push({ a: i, b: i + 4, w: 1 + (i * 5 + 2) % 9 });
                }
            }
            setGraph(list, links, false);
            start = 0;
            target = 11;
        } else if (name === "random") {
            const count = 7 + Math.floor(Math.random() * 3);
            const list = [];
            for (let i = 0; i < count; ++i) {
                const a = 2 * Math.PI * i / count + Math.random() * 0.4;
                list.push({ x: 0.5 + 0.38 * Math.cos(a), y: 0.5 + 0.38 * Math.sin(a) });
            }
            const links = [];
            for (let i = 0; i < count; ++i)
                links.push({ a: i, b: (i + 1) % count, w: 1 + Math.floor(Math.random() * 9) });
            for (let k = 0; k < count / 2; ++k) {
                const a = Math.floor(Math.random() * count), b = Math.floor(Math.random() * count);
                if (a !== b && !links.some(e => (e.a === a && e.b === b) || (e.a === b && e.b === a)))
                    links.push({ a: a, b: b, w: 1 + Math.floor(Math.random() * 9) });
            }
            setGraph(list, links);
            start = 0;
            target = Math.floor(count / 2);
        } else if (name === "clear") {
            setGraph([], []);
            start = 0;
            target = -1;
        }
    }

    Settings {
        category: "graphs"
        property alias graph: page.savedJson
        property alias speed: page.speed
    }

    Component.onCompleted: {
        try {
            const memory = JSON.parse(savedJson);
            directed = memory.directed;
            weighted = memory.weighted;
            algorithm = memory.algorithm || "dijkstra";
            start = memory.start || 0;
            target = memory.target !== undefined ? memory.target : -1;
            setGraph(memory.nodes || [], memory.edges || []);
        } catch (e) {
            example("cities");
        }
        if (nodes.length === 0)
            example("cities");
    }

    Timer {
        interval: 900 / page.speed
        repeat: true
        running: page.playing && page.visible
        onTriggered: {
            if (page.stepIndex + 1 < page.steps.length)
                page.stepIndex++;
            else
                page.playing = false;
        }
    }

    component Chip: Rectangle {
        property string label
        property bool active: false
        signal clicked()
        // Sized both ways, for a Flow and for a RowLayout.
        implicitWidth: chipText.implicitWidth + page.scaled(16)
        implicitHeight: page.scaled(28)
        width: implicitWidth
        height: implicitHeight
        radius: height / 2
        color: active ? page.mixColors(page.pageColor, page.accentColor, 0.28)
                      : page.mixColors(page.pageColor, page.inkColor, chipHit.containsMouse ? 0.13 : 0.06)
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
            font.bold: parent.active
        }
        MouseArea {
            id: chipHit
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
        }
    }

    component Caption: Text {
        Layout.fillWidth: true
        color: page.mixColors(page.pageColor, page.inkColor, 0.55)
        font.family: "iA Writer Mono S"
        font.pixelSize: page.scaled(11)
        wrapMode: Text.Wrap
    }

    GridLayout {
        anchors.fill: parent
        columns: page.stacked ? 1 : 2
        columnSpacing: page.scaled(14)
        rowSpacing: page.scaled(10)

        Flickable {
            id: sideScroll
            readonly property bool scrolls: contentHeight > height + 1
            Layout.preferredWidth: page.stacked ? -1 : Math.max(page.scaled(300), page.width * 0.34)
            Layout.maximumWidth: page.stacked ? Number.POSITIVE_INFINITY : page.scaled(420)
            Layout.fillWidth: page.stacked
            Layout.fillHeight: !page.stacked
            Layout.preferredHeight: page.stacked ? Math.min(side.implicitHeight, page.height * 0.5) : -1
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
                spacing: page.scaled(8)

                Caption { text: qsTr("Algorithm") }
                ComboBox {
                    id: algorithmBox
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.round(page.scaled(16) * 2.3)
                    topInset: 0
                    bottomInset: 0
                    model: page.algorithmList
                    textRole: "name"
                    valueRole: "id"
                    currentIndex: Math.max(0, page.algorithmList.findIndex(a => a.id === page.algorithm))
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(14)
                    Accessible.name: qsTr("Algorithm")
                    onActivated: function(index) {
                        const chosen = page.algorithmList[index];
                        page.algorithm = chosen.id;
                        // Each algorithm wants the kind of graph it works on.
                        if (chosen.directedOnly) page.directed = true;
                        if (chosen.undirectedOnly) page.directed = false;
                        if (chosen.needsWeights) page.weighted = true;
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: page.info ? page.info.about : ""
                    wrapMode: Text.Wrap
                    color: page.mixColors(page.pageColor, page.inkColor, 0.75)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(12)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: page.scaled(8)
                    visible: page.info && (page.info.needsStart || page.info.needsTarget) && page.nodes.length > 0

                    Caption { Layout.fillWidth: false; text: qsTr("From"); visible: page.info.needsStart }
                    ComboBox {
                        id: startBox
                        visible: page.info.needsStart
                        Layout.preferredWidth: page.scaled(80)
                        model: page.nodes.map((n, i) => graphLab.nodeName(i))
                        onActivated: function(index) { page.start = index; }
                        font.family: "iA Writer Mono S"
                        Accessible.name: qsTr("From")
                    }
                    Caption { Layout.fillWidth: false; text: qsTr("to"); visible: page.info.needsTarget }
                    ComboBox {
                        id: targetBox
                        visible: page.info.needsTarget
                        Layout.preferredWidth: page.scaled(80)
                        model: ["—"].concat(page.nodes.map((n, i) => graphLab.nodeName(i)))
                        onActivated: function(index) { page.target = index - 1; }
                        font.family: "iA Writer Mono S"
                        Accessible.name: qsTr("To")
                    }
                    Item { Layout.fillWidth: true }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: page.scaled(6)
                    Chip {
                        label: (page.directed ? "☑ " : "☐ ") + qsTr("Directed")
                        active: page.directed
                        onClicked: page.directed = !page.directed
                    }
                    Chip {
                        label: (page.weighted ? "☑ " : "☐ ") + qsTr("Weights")
                        active: page.weighted
                        onClicked: page.weighted = !page.weighted
                    }
                }

                // Playback: back to the start, a step back, play, a step on,
                // to the answer.
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: playback.implicitHeight + page.scaled(20)
                    radius: 10
                    color: page.mixColors(page.pageColor, page.inkColor, 0.05)
                    border.width: 1
                    border.color: page.mixColors(page.pageColor, page.inkColor, 0.14)

                    ColumnLayout {
                        id: playback
                        anchors.fill: parent
                        anchors.margins: page.scaled(10)
                        spacing: page.scaled(8)

                        RowLayout {
                            spacing: page.scaled(6)
                            Repeater {
                                model: [
                                    { label: "⏮", tip: qsTr("First step"), act: () => { page.playing = false; page.stepIndex = 0; } },
                                    { label: "◀", tip: qsTr("Step back"), act: () => { page.playing = false; page.stepIndex = Math.max(0, page.stepIndex - 1); } },
                                    { label: "play", tip: qsTr("Play"), act: () => {
                                        if (!page.playing && page.stepIndex >= page.steps.length - 1)
                                            page.stepIndex = 0;
                                        page.playing = !page.playing;
                                    } },
                                    { label: "▶", tip: qsTr("Step on"), act: () => { page.playing = false; page.stepIndex = Math.min(page.steps.length - 1, page.stepIndex + 1); } },
                                    { label: "⏭", tip: qsTr("Last step"), act: () => { page.playing = false; page.stepIndex = page.steps.length - 1; } }
                                ]
                                Rectangle {
                                    width: page.scaled(modelData.label === "play" ? 48 : 36)
                                    height: page.scaled(34)
                                    radius: 8
                                    color: modelData.label === "play"
                                        ? page.mixColors(page.pageColor, page.accentColor, playHit.containsMouse ? 0.45 : 0.32)
                                        : page.mixColors(page.pageColor, page.inkColor, playHit.containsMouse ? 0.14 : 0.07)
                                    Accessible.role: Accessible.Button
                                    Accessible.name: modelData.tip
                                    Text {
                                        anchors.centerIn: parent
                                        text: modelData.label === "play" ? (page.playing ? "⏸" : "⏵") : modelData.label
                                        color: page.inkColor
                                        font.pixelSize: page.scaled(16)
                                    }
                                    MouseArea {
                                        id: playHit
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: modelData.act()
                                    }
                                }
                            }
                            Text {
                                Layout.leftMargin: page.scaled(4)
                                text: page.steps.length > 0 ? qsTr("Step %1 of %2").arg(page.stepIndex + 1).arg(page.steps.length) : ""
                                color: page.mixColors(page.pageColor, page.inkColor, 0.6)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(11)
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Caption { Layout.fillWidth: false; text: qsTr("Speed") }
                            Slider {
                                Layout.fillWidth: true
                                from: 0.3
                                to: 4
                                value: page.speed
                                onMoved: page.speed = value
                                Accessible.name: qsTr("Speed")
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.result.ok ? (page.step ? page.step.text : "") : (page.result.error || "")
                            wrapMode: Text.Wrap
                            color: page.result.ok ? page.inkColor : "#e06c75"
                            font.family: "iA Writer Mono S"
                            font.pixelSize: page.scaled(14)
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    visible: page.result.ok === true
                    implicitHeight: summaryText.implicitHeight + page.scaled(20)
                    radius: 10
                    color: page.mixColors(page.pageColor, page.accentColor, 0.12)
                    border.width: 1
                    border.color: page.mixColors(page.pageColor, page.accentColor, 0.5)
                    Text {
                        id: summaryText
                        anchors.fill: parent
                        anchors.margins: page.scaled(10)
                        text: page.result.summary || ""
                        wrapMode: Text.Wrap
                        color: page.inkColor
                        font.family: "iA Writer Mono S"
                        font.pixelSize: page.scaled(14)
                        font.bold: true
                    }
                }

                Caption { text: qsTr("Examples") }
                Flow {
                    Layout.fillWidth: true
                    spacing: page.scaled(6)
                    Repeater {
                        model: [
                            { key: "cities", label: qsTr("Map of cities") }, { key: "tasks", label: qsTr("Tasks (directed)") },
                            { key: "tree", label: qsTr("Tree") }, { key: "grid", label: qsTr("Grid") },
                            { key: "random", label: qsTr("Random") }, { key: "clear", label: qsTr("Clear") }
                        ]
                        Chip {
                            label: modelData.label
                            onClicked: page.example(modelData.key)
                        }
                    }
                }

                Caption {
                    text: qsTr("Click empty space to add a node and drag a node to move it. With Connect, click two nodes to join them. Double-click a weight to change it. With Delete, click a node or an edge.")
                }
            }
        }

        // ---- The drawing ----
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: page.scaled(220)
            spacing: page.scaled(8)

            RowLayout {
                spacing: page.scaled(6)
                Repeater {
                    model: [
                        { key: "move", label: qsTr("Add and move") },
                        { key: "connect", label: qsTr("Connect") },
                        { key: "delete", label: qsTr("Delete") }
                    ]
                    Chip {
                        label: modelData.label
                        active: page.tool === modelData.key
                        onClicked: {
                            page.tool = modelData.key;
                            page.pending = -1;
                        }
                    }
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: qsTr("%1 nodes, %2 edges").arg(page.nodes.length).arg(page.edges.length)
                    color: page.mixColors(page.pageColor, page.inkColor, 0.55)
                    font.family: "iA Writer Mono S"
                    font.pixelSize: page.scaled(11)
                }
            }

            Rectangle {
                id: board
                objectName: "graphBoard"
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: page.pageColor
                radius: 8
                border.width: 1
                border.color: page.mixColors(page.pageColor, page.inkColor, activeFocus ? 0.3 : 0.16)
                clip: true
                focus: true

                Keys.onPressed: function(event) {
                    if (event.key === Qt.Key_Space) {
                        page.playing = !page.playing;
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Right) {
                        page.stepIndex = Math.min(page.steps.length - 1, page.stepIndex + 1);
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Left) {
                        page.stepIndex = Math.max(0, page.stepIndex - 1);
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Escape) {
                        page.pending = -1;
                    }
                }

                readonly property real radius2: page.scaled(17)

                function nodeAt(x, y) {
                    for (let i = page.nodes.length - 1; i >= 0; --i) {
                        const dx = page.nodes[i].x * canvas.width - x, dy = page.nodes[i].y * canvas.height - y;
                        if (dx * dx + dy * dy <= radius2 * radius2 * 1.4)
                            return i;
                    }
                    return -1;
                }
                function edgeAt(x, y) {
                    let best = -1, bestDistance = page.scaled(8);
                    for (let i = 0; i < page.edges.length; ++i) {
                        const e = page.edges[i];
                        const ax = page.nodes[e.a].x * canvas.width, ay = page.nodes[e.a].y * canvas.height;
                        const bx = page.nodes[e.b].x * canvas.width, by = page.nodes[e.b].y * canvas.height;
                        const lx = bx - ax, ly = by - ay, length2 = lx * lx + ly * ly;
                        const t = length2 > 0 ? Math.max(0, Math.min(1, ((x - ax) * lx + (y - ay) * ly) / length2)) : 0;
                        const d = Math.hypot(ax + t * lx - x, ay + t * ly - y);
                        if (d < bestDistance) {
                            bestDistance = d;
                            best = i;
                        }
                    }
                    return best;
                }

                Canvas {
                    id: canvas
                    anchors.fill: parent
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    Connections {
                        target: page
                        function onNodesChanged() { canvas.requestPaint(); }
                        function onEdgesChanged() { canvas.requestPaint(); }
                        function onDirectedChanged() { canvas.requestPaint(); }
                        function onWeightedChanged() { canvas.requestPaint(); }
                        function onPageColorChanged() { canvas.requestPaint(); }
                    }

                    onPaint: {
                        const ctx = getContext("2d");
                        ctx.reset();
                        const r = board.radius2;
                        const s = page.step;
                        const ink = String(page.inkColor), accent = String(page.accentColor);
                        const faint = String(page.mixColors(page.pageColor, page.inkColor, 0.35));
                        const has = (list, value) => list && list.indexOf(value) >= 0;
                        const px = i => page.nodes[i].x * width, py = i => page.nodes[i].y * height;

                        // Edges first, under the nodes.
                        for (let i = 0; i < page.edges.length; ++i) {
                            const e = page.edges[i];
                            if (e.a >= page.nodes.length || e.b >= page.nodes.length)
                                continue;
                            let ax = px(e.a), ay = py(e.a), bx = px(e.b), by = py(e.b);
                            const length = Math.hypot(bx - ax, by - ay) || 1;
                            const ux = (bx - ax) / length, uy = (by - ay) / length;
                            // Two-way pairs in a directed graph sit side by side.
                            if (page.directed && page.edges.some(o => o.a === e.b && o.b === e.a)) {
                                ax += -uy * 5; ay += ux * 5; bx += -uy * 5; by += ux * 5;
                            }
                            const inPath = s && has(s.path, e.a) && has(s.path, e.b) && has(s.tree, i);
                            const inTree = s && has(s.tree, i);
                            const rejected = s && has(s.rejected, i);
                            ctx.strokeStyle = inPath ? accent : inTree ? "#7fc8a9" : rejected ? "#e06c75" : faint;
                            ctx.lineWidth = inPath ? 5 : inTree ? 4 : 2;
                            ctx.setLineDash(rejected ? [6, 5] : []);
                            ctx.beginPath();
                            ctx.moveTo(ax + ux * r, ay + uy * r);
                            ctx.lineTo(bx - ux * r, by - uy * r);
                            ctx.stroke();
                            ctx.setLineDash([]);
                            if (page.directed) {
                                const tipX = bx - ux * (r + 1), tipY = by - uy * (r + 1);
                                ctx.fillStyle = ctx.strokeStyle;
                                ctx.beginPath();
                                ctx.moveTo(tipX, tipY);
                                ctx.lineTo(tipX - ux * 12 - uy * 6, tipY - uy * 12 + ux * 6);
                                ctx.lineTo(tipX - ux * 12 + uy * 6, tipY - uy * 12 - ux * 6);
                                ctx.closePath();
                                ctx.fill();
                            }
                            if (page.weighted) {
                                const mx = (ax + bx) / 2 - uy * 12, my = (ay + by) / 2 + ux * 12;
                                const label = String(e.w);
                                ctx.font = Math.round(page.scaled(12)) + "px 'iA Writer Mono S'";
                                const w = ctx.measureText(label).width + 8;
                                ctx.fillStyle = String(page.pageColor);
                                ctx.fillRect(mx - w / 2, my - 9, w, 18);
                                ctx.fillStyle = inTree || inPath ? ink : String(page.mixColors(page.pageColor, page.inkColor, 0.75));
                                ctx.textAlign = "center";
                                ctx.textBaseline = "middle";
                                ctx.fillText(label, mx, my);
                            }
                        }

                        // Then the nodes, coloured by what the algorithm is
                        // doing with them.
                        for (let i = 0; i < page.nodes.length; ++i) {
                            const x = px(i), y = py(i);
                            const group = s && s.colors && s.colors[i] >= 0 ? s.colors[i] : -1;
                            let fill = String(page.mixColors(page.pageColor, page.inkColor, 0.1));
                            if (group >= 0)
                                fill = page.groupColors[group % page.groupColors.length];
                            else if (s && has(s.path, i))
                                fill = accent;
                            else if (s && has(s.visited, i))
                                fill = String(page.mixColors(page.pageColor, page.accentColor, 0.55));
                            ctx.fillStyle = fill;
                            ctx.beginPath();
                            ctx.arc(x, y, r, 0, 2 * Math.PI);
                            ctx.fill();
                            let ring = faint, ringWidth = 2;
                            if (s && s.current === i) { ring = "#e5737f"; ringWidth = 4; }
                            else if (s && has(s.frontier, i)) { ring = "#e0b36c"; ringWidth = 3; }
                            else if (i === page.pending) { ring = accent; ringWidth = 4; }
                            ctx.lineWidth = ringWidth;
                            ctx.strokeStyle = ring;
                            ctx.stroke();
                            ctx.fillStyle = group >= 0 || (s && has(s.path, i)) ? String(page.pageColor) : ink;
                            ctx.font = "bold " + Math.round(page.scaled(14)) + "px 'iA Writer Mono S'";
                            ctx.textAlign = "center";
                            ctx.textBaseline = "middle";
                            ctx.fillText(graphLab.nodeName(i), x, y);
                            // The node's number in this step: a distance, an order.
                            const label = s && s.labels ? s.labels[i] : "";
                            if (label) {
                                ctx.font = Math.round(page.scaled(11)) + "px 'iA Writer Mono S'";
                                ctx.fillStyle = "#e0b36c";
                                ctx.fillText(label, x, y - r - 10);
                            }
                            // Start and target flags.
                            if (page.info && page.info.needsStart && i === page.start) {
                                ctx.font = Math.round(page.scaled(10)) + "px 'iA Writer Mono S'";
                                ctx.fillStyle = faint;
                                ctx.fillText("▶", x - r - 9, y);
                            }
                            if (page.info && page.info.needsTarget && i === page.target) {
                                ctx.font = Math.round(page.scaled(10)) + "px 'iA Writer Mono S'";
                                ctx.fillStyle = faint;
                                ctx.fillText("◎", x + r + 9, y);
                            }
                        }
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton
                    property int dragging: -1
                    property bool moved: false
                    cursorShape: page.tool === "delete" ? Qt.ForbiddenCursor
                        : page.tool === "connect" ? Qt.CrossCursor : (dragging >= 0 ? Qt.ClosedHandCursor : Qt.ArrowCursor)

                    onPressed: function(mouse) {
                        board.forceActiveFocus();
                        moved = false;
                        dragging = page.tool === "move" ? board.nodeAt(mouse.x, mouse.y) : -1;
                    }
                    onPositionChanged: function(mouse) {
                        if (dragging >= 0) {
                            moved = true;
                            page.moveNode(dragging, mouse.x / width, mouse.y / height);
                        }
                    }
                    onReleased: function(mouse) {
                        const node = board.nodeAt(mouse.x, mouse.y);
                        if (page.tool === "move") {
                            if (dragging < 0 && !moved && board.edgeAt(mouse.x, mouse.y) < 0)
                                page.addNode(mouse.x / width, mouse.y / height);
                            if (dragging >= 0)
                                page.save();
                        } else if (page.tool === "connect") {
                            if (node < 0 || node === page.pending) {
                                page.pending = -1;
                            } else if (page.pending < 0) {
                                page.pending = node;
                            } else {
                                page.addEdge(page.pending, node);
                                // Carry on from the node just reached, to draw a path quickly.
                                page.pending = node;
                            }
                        } else if (page.tool === "delete") {
                            if (node >= 0)
                                page.removeNode(node);
                            else {
                                const edge = board.edgeAt(mouse.x, mouse.y);
                                if (edge >= 0)
                                    page.removeEdge(edge);
                            }
                        }
                        dragging = -1;
                    }
                    onDoubleClicked: function(mouse) {
                        const edge = board.edgeAt(mouse.x, mouse.y);
                        if (edge < 0 || !page.weighted)
                            return;
                        const e = page.edges[edge];
                        weightEditor.edge = edge;
                        weightEditor.x = (page.nodes[e.a].x + page.nodes[e.b].x) / 2 * width - weightEditor.width / 2;
                        weightEditor.y = (page.nodes[e.a].y + page.nodes[e.b].y) / 2 * height - weightEditor.height / 2;
                        weightEditor.text = String(e.w);
                        weightEditor.visible = true;
                        weightEditor.forceActiveFocus();
                        weightEditor.selectAll();
                    }
                }

                // Typing a new weight right on the edge.
                TextField {
                    id: weightEditor
                    property int edge: -1
                    visible: false
                    width: page.scaled(80)
                    horizontalAlignment: Text.AlignHCenter
                    font.family: "iA Writer Mono S"
                    onAccepted: {
                        page.setWeight(edge, text);
                        visible = false;
                        board.forceActiveFocus();
                    }
                    onActiveFocusChanged: if (!activeFocus) visible = false
                    Keys.onEscapePressed: {
                        visible = false;
                        board.forceActiveFocus();
                    }
                }

                // A key to the colours.
                Row {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: page.scaled(10)
                    spacing: page.scaled(12)
                    Repeater {
                        model: [
                            { color: "#e5737f", label: qsTr("now") },
                            { color: "#e0b36c", label: qsTr("waiting") },
                            { color: String(page.mixColors(page.pageColor, page.accentColor, 0.55)), label: qsTr("done") },
                            { color: "#7fc8a9", label: qsTr("chosen edge") },
                            { color: String(page.accentColor), label: qsTr("answer") }
                        ]
                        Row {
                            spacing: page.scaled(4)
                            Rectangle {
                                width: page.scaled(10)
                                height: width
                                radius: width / 2
                                anchors.verticalCenter: parent.verticalCenter
                                color: modelData.color
                            }
                            Text {
                                text: modelData.label
                                color: page.mixColors(page.pageColor, page.inkColor, 0.6)
                                font.family: "iA Writer Mono S"
                                font.pixelSize: page.scaled(10)
                            }
                        }
                    }
                }
            }
        }
    }
}
