import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: win
    width: 400
    height: 568
    minimumWidth: 300
    minimumHeight: 430
    visible: false
    title: qsTr("Calculator")

    readonly property bool darkMode: backend.darkMode
    readonly property color pageColor: backend.themeBackground
    readonly property color inkColor: backend.themeForeground
    // Every hardcoded size in the interface is expressed at the 400 × 568
    // design size; resizing the window scales the whole face with it. The
    // launch size below already includes the desktop text scale. A scale
    // change while the window is open waits until the next launch.
    readonly property real uiScale: Math.min(width / 400, height / 568)

    function mixColors(base, tint, amount) {
        return Qt.rgba(
            base.r + (tint.r - base.r) * amount,
            base.g + (tint.g - base.g) * amount,
            base.b + (tint.b - base.b) * amount, 1);
    }
    readonly property color mutedColor: mixColors(pageColor, inkColor, 0.5)

    function scaledSize(pixels) {
        return Math.max(1, Math.round(pixels * uiScale));
    }

    Material.theme: darkMode ? Material.Dark : Material.Light
    Material.accent: backend.themeAccent
    color: pageColor

    // Which face is showing: 0 Scientific, 1 Graphing, 2 Integral,
    // 3 Solver, 4 Units, 5 Programmer, 6 Geometry, 7 Physics, 8 Chemistry,
    // 9 Graphs.
    property int mode: 0
    readonly property int modeCount: 10
    function isWide(face) { return (face >= 1 && face <= 3) || face >= 6; }
    // Each face's comfortable size, as a multiple of the 400 × 568 design size:
    // the plots want room beside their inputs, and the busier keypads want
    // more height.
    function sizeFactors(face) {
        if (isWide(face)) return { w: 2.4, h: 1.2 };
        if (face === 0) return { w: 1.1, h: 1.2 };
        if (face === 4) return { w: 1.05, h: 1.15 };
        if (face === 5) return { w: 1.1, h: 1.28 };
        return { w: 1, h: 1 };
    }
    readonly property var curveColors: [backend.themeAccent, "#e5737f", "#7fc8a9",
                                    "#6fa8dc", "#c792ea", "#e0b36c"]

    function setMode(next) {
        if (next === mode)
            return;
        const size = backend.defaultWindowSize();
        const factors = sizeFactors(next);
        // Never larger than the screen, less a margin for the bar and gaps.
        const target = {
            w: Math.min(Math.round(size.width * factors.w), Math.round(Screen.desktopAvailableWidth * 0.94)),
            h: Math.min(Math.round(size.height * factors.h), Math.round(Screen.desktopAvailableHeight * 0.92))
        };
        // Grow whenever the face needs more room than the window has; shrink
        // only when leaving a plot for a keypad, so a size the user picked
        // survives switching back and forth.
        let w = width, h = height;
        if (w < target.w * 0.95) w = target.w;
        if (h < target.h * 0.95) h = target.h;
        if (!isWide(next) && isWide(mode) && w > target.w * 1.4) {
            w = target.w;
            h = target.h;
        }
        if (w !== width || h !== height) {
            width = w;
            height = h;
            // A compositor may ignore the window's own resize, as Hyprland
            // does for a floating window, so ask it too.
            backend.requestWindowSize(w, h);
        }
        mode = next;
        Qt.callLater(function() {
            const pages = [scientificPage, graphPage, integralPage, solverPage, unitsPage, programmerPage,
                           geometryPage, physicsPage, chemistryPage, graphsPage];
            pages[mode].focusEntry();
        });
    }

    Shortcut { sequence: "Ctrl+1"; context: Qt.ApplicationShortcut; onActivated: win.setMode(0) }
    Shortcut { sequence: "Ctrl+2"; context: Qt.ApplicationShortcut; onActivated: win.setMode(1) }
    Shortcut { sequence: "Ctrl+3"; context: Qt.ApplicationShortcut; onActivated: win.setMode(2) }
    Shortcut { sequence: "Ctrl+4"; context: Qt.ApplicationShortcut; onActivated: win.setMode(3) }
    Shortcut { sequence: "Ctrl+5"; context: Qt.ApplicationShortcut; onActivated: win.setMode(4) }
    Shortcut { sequence: "Ctrl+6"; context: Qt.ApplicationShortcut; onActivated: win.setMode(5) }
    Shortcut { sequence: "Ctrl+7"; context: Qt.ApplicationShortcut; onActivated: win.setMode(6) }
    Shortcut { sequence: "Ctrl+8"; context: Qt.ApplicationShortcut; onActivated: win.setMode(7) }
    Shortcut { sequence: "Ctrl+9"; context: Qt.ApplicationShortcut; onActivated: win.setMode(8) }
    Shortcut { sequence: "Ctrl+0"; context: Qt.ApplicationShortcut; onActivated: win.setMode(9) }
    // Ctrl+Tab steps through the modes, as through tabs in a browser.
    Shortcut { sequence: "Ctrl+Tab"; context: Qt.ApplicationShortcut; onActivated: win.setMode((win.mode + 1) % win.modeCount) }
    Shortcut { sequence: "Ctrl+Shift+Tab"; context: Qt.ApplicationShortcut; onActivated: win.setMode((win.mode + win.modeCount - 1) % win.modeCount) }

    // The app's language: Omarchy's by default, or any of Omarchy's
    // languages picked here for this app alone.
    Rectangle {
        id: languageButton
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 10
        anchors.rightMargin: 12
        height: modeBar.implicitHeight
        width: languageLabel.implicitWidth + height * 0.7
        radius: Math.min(8, height * 0.25)
        color: win.mixColors(win.pageColor, win.inkColor,
                             languageMenu.visible ? 0.16 : (languageHit.containsMouse ? 0.1 : 0.05))
        Accessible.role: Accessible.ButtonMenu
        Accessible.name: qsTr("Language")

        Text {
            id: languageLabel
            anchors.centerIn: parent
            // A globe and the code, marked when it differs from Omarchy's.
            text: "🌐 " + translator.language.toUpperCase() + (translator.override !== "" ? "•" : "")
            color: win.inkColor
            font.family: "iA Writer Mono S"
            font.pixelSize: modeBar.fontPixelSize
        }
        MouseArea {
            id: languageHit
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: languageMenu.visible ? languageMenu.close() : languageMenu.open()
        }

        Menu {
            id: languageMenu
            objectName: "languageMenu"
            y: languageButton.height + 4
            x: languageButton.width - width
            width: Math.min(win.width - 24, modeBar.fontPixelSize * 26)
            height: Math.min(implicitHeight, win.height - languageButton.height - 30)
            font.family: "iA Writer Mono S"
            background: Rectangle {
                implicitWidth: 200
                color: win.mixColors(win.pageColor, win.inkColor, 0.07)
                border.width: 1
                border.color: win.mixColors(win.pageColor, win.inkColor, 0.2)
                radius: 8
            }
            // Read when it opens: the list doesn't change while it runs.
            property var choices: []
            onAboutToShow: choices = translator.languages()

            MenuItem {
                text: qsTr("Same as Omarchy") + " · " + translator.omarchyLanguage.toUpperCase()
                font.bold: translator.override === ""
                checkable: true
                checked: translator.override === ""
                onTriggered: translator.choose("")
            }
            MenuSeparator {}

            Instantiator {
                model: languageMenu.choices
                onObjectAdded: function(index, object) { languageMenu.insertItem(index + 2, object); }
                onObjectRemoved: function(index, object) { languageMenu.removeItem(object); }

                MenuItem {
                    // A partly translated language says how far it goes:
                    // the rest shows in English.
                    text: (modelData.name === modelData.englishName
                           // Isolated, so a right-to-left name keeps its place.
                           ? modelData.name : modelData.englishName + " · \u2068" + modelData.name + "\u2069")
                        + (modelData.coverage < 95 ? "  " + modelData.coverage + "%" : "")
                    checkable: true
                    checked: translator.override === modelData.code
                    font.bold: translator.language === modelData.code
                    onTriggered: translator.choose(modelData.code)
                }
            }
        }
    }

    ModeBar {
        id: modeBar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: languageButton.left
        anchors.topMargin: 10
        anchors.leftMargin: 12
        anchors.rightMargin: 8
        current: win.mode
        labels: [qsTr("Scientific"), qsTr("Graphing"), qsTr("Integral"),
                 qsTr("Solver"), qsTr("Units"), qsTr("Programmer"), qsTr("Geometry"),
                 qsTr("Physics"), qsTr("Chemistry"), qsTr("Graphs")]
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        fontPixelSize: Math.max(11, Math.min(14, Math.round(win.width / 34)))
        onSelected: function(index) { win.setMode(index); }
    }

    readonly property real pageScale: Math.max(0.8, Math.min(1.4, Math.min(width / 900, height / 600) * 1.15))

    ScientificPage {
        id: scientificPage
        visible: win.mode === 0
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: Math.max(0.8, Math.min(1.6, Math.min(win.width / 420, win.height / 640)))
    }

    GraphPage {
        id: graphPage
        visible: win.mode === 1
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        curveColors: win.curveColors
        uiScale: win.pageScale
    }

    IntegralPage {
        id: integralPage
        visible: win.mode === 2
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: win.pageScale
    }

    SolverPage {
        id: solverPage
        visible: win.mode === 3
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        secondColor: win.curveColors[1]
        uiScale: win.pageScale
    }

    UnitsPage {
        id: unitsPage
        visible: win.mode === 4
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: Math.max(0.8, Math.min(1.6, Math.min(win.width / 420, win.height / 640)))
    }

    ProgrammerPage {
        id: programmerPage
        visible: win.mode === 5
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: Math.max(0.8, Math.min(1.6, Math.min(win.width / 420, win.height / 700)))
    }

    FormulaPage {
        id: geometryPage
        objectName: "geometryPage"
        field: "geometry"
        visible: win.mode === 6
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: win.pageScale
    }

    FormulaPage {
        id: physicsPage
        objectName: "physicsPage"
        field: "physics"
        visible: win.mode === 7
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: win.pageScale
    }

    ChemistryPage {
        id: chemistryPage
        objectName: "chemistryPage"
        visible: win.mode === 8
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: win.pageScale
    }

    GraphsPage {
        id: graphsPage
        objectName: "graphsPage"
        visible: win.mode === 9
        anchors.top: modeBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        pageColor: win.pageColor
        inkColor: win.inkColor
        accentColor: backend.themeAccent
        uiScale: win.pageScale
    }

    Shortcut {
        sequence: "Ctrl+Q"
        context: Qt.ApplicationShortcut
        onActivated: win.close()
    }

    Component.onCompleted: {
        // Chosen once. Hyprland reports a normal float as maximized, so a
        // saved rectangle was the tiled size and the next launch filled the
        // screen. Position stays with the compositor.
        // The first face, Scientific, is a little larger than the design size.
        const size = backend.defaultWindowSize();
        const factors = sizeFactors(mode);
        width = Math.round(size.width * factors.w);
        height = Math.round(size.height * factors.h);
        visible = true;
    }
}
