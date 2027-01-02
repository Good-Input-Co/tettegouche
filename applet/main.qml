/* SPDX-License-Identifier: GPL-2.0-or-later */

import QtQuick
import org.kde.kirigami as Kirigami
import QtQuick.Window
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid

PlasmoidItem {
    id: root
    // A duration at Plasma's animation speed: 1 ms when it is instant.
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)); }

    Plasmoid.icon: "co.goodinput.tettegouche-logo"
    // The panel takes the keys only from Search's key until Search has them,
    // never once Search is shown: a panel that asks for the keys then takes
    // them from Search mid-word.
    property bool holdingKeys: false
    Plasmoid.status: PlasmaCore.Types.ActiveStatus
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    activationTogglesExpanded: false
    readonly property bool vertical: Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property bool animateIndicator: Plasmoid.configuration.animateIndicator !== false
    // The launcher is a touch square at the panel's start with its dot centred
    // in it. A filled disc weighs more than an outlined status icon, so the dot
    // is a little smaller than one.
    readonly property int dotWidth: hasLauncher && !dotPlace ? 44 : 0
    // A host with a row of its own beside the widget may seat the dot and the
    // microphone in it, each in a place the host draws, and takes them back
    // with null. The islands, the doors and what voice says stay here.
    property Item dotPlace: null
    property Item voicePlace: null
    // Where the dot is along this widget, read as a slide from it begins.
    property real dotAt: 0
    // The microphone's pearl beside it, once it is turned on and where the
    // voice package is installed. On a panel down a side of the screen there
    // is no room for its island, and Search's own field has the microphone.
    readonly property bool voiceOn: Plasmoid.configuration.voicePearl === true
    onVoiceOnChanged: Plasmoid.voice.want(voiceOn)
    readonly property bool hasVoice: hasLauncher && !vertical && voiceOn && Plasmoid.voice.offered
    readonly property int endpointWidth: dotWidth + (hasVoice ? voicePearl.restWidth : 0)
    // What its island takes of the islands' room while it is out, where they
    // can spare it; where they can't, they step aside until it is done.
    readonly property int voiceTakes: hasVoice && voicePearl.out ? voicePearl.reach + 8 : 0
    readonly property bool voiceFits: width - endpointWidth - voiceTakes >= Math.max(1, ambient.minimumUsefulWidth)
    // Where the dot sits: before the islands, after them, or nowhere, for a
    // widget holding islands alone. A host that sets the dot beside a
    // centred row of its own puts it at the end, nearest that row, and a
    // second widget beyond the row can carry the islands that go there.
    readonly property string launcherPlacement: Plasmoid.configuration.launcherPlacement || "start"
    readonly property bool hasLauncher: launcherPlacement !== "none"
    // How the dot is drawn: the pearl, or a host's magnifier mark in its place.
    readonly property bool magnifier: Plasmoid.configuration.pearlLook === "magnifier"
    readonly property bool launcherAtEnd: hasLauncher && launcherPlacement === "end" && !vertical
    // Which islands this widget shows: every kind, media alone, every kind
    // but media, or, where a host keeps the doors in the screen's corner:
    // "live", what comes and goes, with the notes that show there, and
    // "doors", the doors themselves behind their chevron.
    readonly property string ambientShows: Plasmoid.configuration.ambientShows || "all"
    // The sorts of island the settings show here, and those of them left
    // to a Search before this one on the same panel: two widgets set alike
    // still show each island once.
    readonly property var islandsShown: {
        if (!showAmbient || vertical) return [];
        const doors = [];
        const pinned = [];
        if (Plasmoid.configuration.showQuickNote !== false) {
            doors.push("note");
            pinned.push("pinned");
        }
        if (Plasmoid.configuration.showLayoutsIsland !== false) doors.push("layouts");
        if (Plasmoid.configuration.showTerminalIsland === true) doors.push("terminal");
        if (Plasmoid.configuration.showDesktopIsland !== false) doors.push("desktop");
        if (ambientShows === "live") return ["media", "others"].concat(pinned);
        if (ambientShows === "doors") return doors;
        const rest = ["others"].concat(doors, pinned);
        return ambientShows === "media" ? ["media"] : ambientShows === "others" ? rest : ["media"].concat(rest);
    }
    onIslandsShownChanged: Plasmoid.islandsShown = islandsShown
    function leftToAnother(sort) { return Plasmoid.islandsLeft.indexOf(sort) >= 0; }
    function shows(activity) {
        // The button and the island for those put away are two places, each
        // with a widget of its own to show it.
        if (activity.kind === "terminal") return terminalDoor || terminalHere;
        const sort = activity.kind === "note" && ambientShows === "live" ? "pinned"
            : activity.kind === "media" || activity.kind === "note" || activity.kind === "layouts"
            || activity.kind === "desktop" ? activity.kind : "others";
        if (leftToAnother(sort)) return false;
        // The quick note's, Layouts' and Show desktop's islands, unless the
        // widget's settings turn them off.
        if (activity.kind === "note" && Plasmoid.configuration.showQuickNote === false) return false;
        if (activity.kind === "layouts" && Plasmoid.configuration.showLayoutsIsland === false) return false;
        if (activity.kind === "desktop" && Plasmoid.configuration.showDesktopIsland === false) return false;
        if (ambientShows === "live") return activity.kind !== "layouts" && activity.kind !== "desktop";
        if (ambientShows === "doors") return activity.kind === "note" || activity.kind === "layouts"
            || activity.kind === "desktop";
        if (ambientShows === "media") return activity.kind === "media";
        if (ambientShows === "others") return activity.kind !== "media";
        return true;
    }
    readonly property bool terminalDoor: islandsShown.indexOf("terminal") >= 0 && !leftToAnother("terminal")
    // One put away shows as an island beside the corner's doors, or, where
    // they leave it no room, with the islands that come and go. Each widget
    // says how well it could show it, and the panel's best one does.
    readonly property bool terminalHere: Plasmoid.terminalHere
    readonly property int terminalClaim: !showAmbient || vertical || ambientShows === "media" ? 0
        : ambientShows === "doors" ? (ambient.terminalFits ? 3 : 1) : 2
    onTerminalClaimChanged: Plasmoid.claimTerminal(ambient, terminalClaim)
    readonly property var terminalRow: terminalHere || terminalDoor
        ? Plasmoid.ambientActivities.find(activity => activity.kind === "terminal") || null : null
    // Asks for a terminal on the side of the screen its island is on, out of
    // `from` and, for the one it takes the place of, into the island.
    function askTerminal(action, session, from) {
        if (!terminalRow) return;
        const asked = Plasmoid.terminalPlace(from);
        asked.id = session;
        Plasmoid.invokeActivity(terminalRow.id, terminalRow.generation, action, asked);
    }

    // Where the host sets nothing, as on an ordinary panel, the islands
    // gather against the dot and the widget is the dot and its islands, so
    // whatever stands next on the panel follows straight after them.
    readonly property string hostAlign: Plasmoid.configuration.ambientAlign || ""
    readonly property bool besideDot: hostAlign === ""
    readonly property string ambientAlign: hostAlign || (launcherAtEnd ? "end" : "start")
    // With Ambient off the widget is the launcher's dot alone.
    readonly property bool showAmbient: Plasmoid.configuration.showAmbient !== false
    readonly property int ambientCoreWidth: showAmbient ? ambient.minimumUsefulWidth : 0
    // While this widget shows the quick note's island, folded notes are left
    // to it rather than to a dot over their window.
    readonly property bool showsNoteIsland: showAmbient && !vertical && ambientShows !== "media"
        && ambientShows !== "doors" && Plasmoid.configuration.showQuickNote !== false
        && !leftToAnother(ambientShows === "live" ? "pinned" : "note")
    // A host reads this to give the doors the screen's own corner.
    readonly property bool standsInCorner: showAmbient && !vertical && ambientShows === "doors"
    onShowsNoteIslandChanged: Plasmoid.showNoteIsland(showsNoteIsland)
    property int responsiveMeasuredWidth: endpointWidth
    // Plasma's own word for a panel drawn black, which Shuffle's band gives
    // while a card is up; the island turns black with it.
    readonly property bool bandOpaque: (Plasmoid.containmentDisplayHints
        & PlasmaCore.Types.ContainmentPrefersOpaqueBackground) !== 0
    property var island: null
    AmbientColors {
        id: tone
        theme: root.Kirigami.Theme
    }

    Connections {
        target: Plasmoid
        function onInvocationRequested() {
            // The panel is already on screen and Search may not be yet: it
            // takes the keys at once, through Plasma's own panel focus, and
            // passes on whatever is typed until Search takes them.
            if (!root.hasLauncher) return;
            root.holdingKeys = true;
            Plasmoid.status = PlasmaCore.Types.AcceptingInputStatus;
            launcherButton.forceActiveFocus(Qt.ShortcutFocusReason);
            // Plasma gives the panel's first item focus as it takes the keys:
            // the dot takes it back, so no letter lands on another widget.
            Qt.callLater(() => { if (root.holdingKeys) launcherButton.forceActiveFocus(Qt.ShortcutFocusReason); });
            if (root.Window.window) root.Window.window.requestActivate();
            keysHeld.restart();
        }
        function onLauncherActiveChanged() {
            if (!Plasmoid.launcherActive) root.releaseKeys();
            else if (root.hasVoice) Plasmoid.showPearl(voicePearl.key);
        }
    }
    function releaseKeys() {
        keysHeld.stop();
        if (!root.holdingKeys) return;
        root.holdingKeys = false;
        Plasmoid.status = PlasmaCore.Types.ActiveStatus;
    }
    // Search takes the keys as it shows, and the panel lets go as they leave
    // it. Should Search never come, the panel lets go anyway.
    Timer {
        id: keysHeld
        interval: 3000
        onTriggered: root.releaseKeys()
    }
    Connections {
        target: root.Window.window
        enabled: root.holdingKeys
        function onActiveChanged() {
            if (!root.Window.window) return;
            if (root.Window.window.active) launcherButton.forceActiveFocus(Qt.ShortcutFocusReason);
            else root.releaseKeys();
        }
    }

    // This launcher has one panel surface and opens a separate application.
    // As in Temperance, render direct contents and size the root itself.
    // A compactRepresentation alone is never instantiated by Plasma.
    implicitWidth: vertical ? endpointWidth : responsiveMeasuredWidth
    implicitHeight: 42
    Layout.fillWidth: false
    Layout.fillHeight: false
    Layout.minimumWidth: vertical ? endpointWidth : endpointWidth + ambientCoreWidth
    Layout.preferredWidth: implicitWidth
    Layout.maximumWidth: implicitWidth
    Layout.minimumHeight: implicitHeight
    Layout.preferredHeight: implicitHeight
    Layout.maximumHeight: implicitHeight

    toolTipMainText: voicePearl.hovered ? i18n("Search by voice") : Plasmoid.productName
    toolTipSubText: voicePearl.hovered ? "" : Plasmoid.launcherActive
        ? i18n("Launcher is open")
        : i18n("Find an application")

    function refreshResponsiveWidth() {
        if (vertical || !showAmbient) {
            responsiveMeasuredWidth = endpointWidth + voiceTakes;
            return;
        }
        const minimum = endpointWidth + ambientCoreWidth;
        if (besideDot) {
            // The islands whole, or the room they still hold while one
            // leaves; the panel gives less where it has less, and they shed
            // pieces to fit.
            const islands = Math.ceil(Math.max(ambient.naturalWidth, ambient.occupiedWidth));
            responsiveMeasuredWidth = Math.max(minimum, endpointWidth + islands, endpointWidth + voiceTakes);
            return;
        }
        Plasmoid.watchPanelGeometry(root);
        const measured = Plasmoid.availablePanelWidth(root, minimum, 6);
        if (Math.abs(measured - responsiveMeasuredWidth) > 1)
            responsiveMeasuredWidth = measured;
    }

    onVerticalChanged: Qt.callLater(refreshResponsiveWidth)
    onAmbientCoreWidthChanged: Qt.callLater(refreshResponsiveWidth)
    onBesideDotChanged: Qt.callLater(refreshResponsiveWidth)
    onEndpointWidthChanged: Qt.callLater(refreshResponsiveWidth)
    onVoiceTakesChanged: Qt.callLater(refreshResponsiveWidth)
    onVisibleChanged: Qt.callLater(refreshResponsiveWidth)
    onShowAmbientChanged: {
        if (!showAmbient && island) island.dismiss();
        Qt.callLater(refreshResponsiveWidth);
    }
    Component.onCompleted: {
        Qt.callLater(refreshResponsiveWidth);
        Plasmoid.islandsShown = islandsShown;
        Plasmoid.showNoteIsland(showsNoteIsland);
        Plasmoid.claimTerminal(ambient, terminalClaim);
    }

    Connections {
        target: Plasmoid
        function onPanelGeometryChanged() { Qt.callLater(root.refreshResponsiveWidth); }
        // Search asked for an island in the band, Layouts or Quick
        // actions: one widget on Search's display opens it, islands shown
        // or not.
        function onIslandRequested(kind, output) {
            if (kind === "layouts" && !Plasmoid.keepsLayouts) {
                // Said in the journal, so a card that does not open is found.
                console.info("Tettegouche: Layouts asked for, but Core keeps no layouts here");
                return;
            }
            if (kind === "quickActions" ? Plasmoid.configuration.quickActions === false
                    : kind !== "layouts") return;
            if (output.length > 0 && Plasmoid.screenName(root) !== output) return;
            // One widget opens it, however many hear the request.
            if (!Plasmoid.claimIsland(kind)) return;
            root.openIsland(kind);
        }
    }

    AmbientSurface {
        id: ambient
        objectName: "tettegouche-ambient-surface"
        visible: root.showAmbient && !root.vertical && width > 0
        // Placed by position rather than by anchors, so the dot can change
        // sides while the widget runs.
        x: root.launcherAtEnd ? 0 : root.endpointWidth + taken
        width: Math.max(0, parent.width - root.endpointWidth - taken)
        // The voice island's room, given as it grows and taken back after.
        property real taken: root.voiceFits ? root.voiceTakes : 0
        Behavior on taken {
            enabled: root.animateIndicator
            NumberAnimation { duration: root.ms(320); easing.type: Easing.OutCubic }
        }
        readonly property bool aside: root.scrubbing || (root.voiceTakes > 0 && !root.voiceFits)
        enabled: !aside
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        // The doors take the band while a slide from the dot is on it.
        opacity: aside ? 0 : 1
        Behavior on opacity {
            enabled: root.animateIndicator
            NumberAnimation { duration: root.ms(140); easing.type: Easing.OutCubic }
        }
        activities: Plasmoid.ambientActivities.filter(activity => root.shows(activity))
        everything: Plasmoid.ambientActivities
        align: root.ambientAlign
        onNaturalWidthChanged: if (root.besideDot) Qt.callLater(root.refreshResponsiveWidth)
        onOccupiedWidthChanged: if (root.besideDot) Qt.callLater(root.refreshResponsiveWidth)
        outlined: Plasmoid.configuration.islandOutline !== false
        cornered: root.standsInCorner
        doorsOut: Plasmoid.configuration.doorsOut === true
        onDoorsKept: out => Plasmoid.configuration.doorsOut = out
        doorless: root.ambientShows === "live"
        outward: root.ambientShows === "live" && root.ambientAlign === "end"
        doorOrder: Plasmoid.configuration.doorOrder || "layouts,desktop"
        spacing: Plasmoid.configuration.islandSpacing || 0
        musicSize: Plasmoid.configuration.musicSize || ""
        onMusicSized: size => Plasmoid.configuration.musicSize = size
        opaque: root.bandOpaque
        rises: Plasmoid.location !== PlasmaCore.Types.TopEdge
        monotonicClock: () => Plasmoid.monotonicNowUs()
        onInvokeRequested: (activityId, generation, action, value) =>
            Plasmoid.invokeActivity(activityId, generation, action, value)
        onOpenRequested: kind => root.openIsland(kind)
        onDrawerRequested: drawer => Plasmoid.openDrawer(drawer)
        terminalDoor: root.terminalDoor
        terminalHere: root.terminalHere
        onTerminalRequested: (action, session, from) => root.askTerminal(action, session, from)
        noteCard: !!Plasmoid.quickNote && Plasmoid.quickNote.available
        onKindsChanged: if (root.island && root.island.kind !== "layouts" && root.island.kind !== "quickActions"
                            && root.island.kind !== "note"
                            && kinds.length === 0) root.island.dismiss()
    }

    // What lies over the terminal in sight: its lock, its minimize button and
    // the line at its foot.
    TerminalControls {
        row: root.terminalHere ? root.terminalRow : null
        applet: Plasmoid
        surface: ambient
        // Each of these says where in place of which: a terminal opens, or goes
        // away, at its island.
        onAsked: (action, value) => action === "new" || action === "minimize" || action === "show"
            ? root.askTerminal(action, value, null)
            : root.terminalRow && Plasmoid.invokeActivity(root.terminalRow.id, root.terminalRow.generation, action, value)
    }

    // The corner's door under a slide, named above the band, where the finger
    // choosing it does not cover the word.
    PlasmaCore.Dialog {
        id: doorName
        type: PlasmaCore.Dialog.Tooltip
        location: PlasmaCore.Types.Floating
        backgroundHints: PlasmaCore.Dialog.NoBackground
        flags: Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
        visualParent: ambient.corner.choice ? ambient.corner.itemFor(ambient.corner.choice) : null
        visible: visualParent !== null && ambient.corner.sliding
        mainItem: Item {
            width: doorNameFace.width
            height: doorNameFace.height + 8
            Rectangle {
                id: doorNameFace
                width: doorNameText.implicitWidth + 28
                height: 34
                radius: height / 2
                color: tone.keyFill
                border.width: 1
                border.color: tone.wash(0.12)
                Text {
                    id: doorNameText
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: ambient.corner.choiceName
                    color: tone.text
                    font.pixelSize: Letters.within(14, 30)
                    font.weight: Font.DemiBold
                }
            }
        }
    }

    // What voice hears and what came of it, said above the microphone where a
    // full dock leaves its island no room for words. The newest stay in view.
    component VoiceLabel: PlasmaCore.Dialog {
        id: label
        property alias text: words.text
        default property alias more: key.data
        type: PlasmaCore.Dialog.Tooltip
        location: PlasmaCore.Types.Floating
        backgroundHints: PlasmaCore.Dialog.NoBackground
        visualParent: voicePearl.key
        mainItem: Item {
            width: face.width
            height: face.height + 8
            Rectangle {
                id: face
                width: words.width + 28 + (key.width > 0 ? key.width - 1 : 0)
                height: 34
                radius: height / 2
                color: tone.keyFill
                border.width: 1
                border.color: tone.wash(0.12)
                Text {
                    id: words
                    objectName: "voice-says"
                    x: 14
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, 320)
                    elide: Text.ElideLeft
                    textFormat: Text.PlainText
                    color: tone.text
                    font.pixelSize: Letters.within(14, 30)
                    font.weight: Font.DemiBold
                }
                Item {
                    id: key
                    x: words.x + words.width + 10
                    width: childrenRect.width
                    height: parent.height
                }
            }
        }
    }
    readonly property bool voiceNeedsMicrophone: voicePearl.above !== "" && voicePearl.outcome === "mic"
    VoiceLabel {
        flags: Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
        visible: root.hasVoice && voicePearl.above !== "" && !root.voiceNeedsMicrophone
        text: voicePearl.above
    }
    // No microphone to hear with: the way to where one is chosen, as on the island.
    VoiceLabel {
        flags: Qt.WindowDoesNotAcceptFocus
        visible: root.hasVoice && root.voiceNeedsMicrophone
        text: voicePearl.above
        VoiceSoundKey { objectName: "voice-says-sound"; colors: tone; voice: Plasmoid.voice; anchors.verticalCenter: parent.verticalCenter }
    }

    // What a saved layout moved here, said over the fold it has no room to
    // leave.
    Timer {
        interval: Kirigami.Units.toolTipDelay
        running: ambient.movedHinted
        onTriggered: movedHint.visible = true
    }
    Connections {
        target: ambient
        function onMovedHintedChanged() { if (!ambient.movedHinted) movedHint.visible = false; }
    }
    PlasmaCore.Dialog {
        id: movedHint
        type: PlasmaCore.Dialog.Tooltip
        location: PlasmaCore.Types.Floating
        backgroundHints: PlasmaCore.Dialog.NoBackground
        flags: Qt.WindowDoesNotAcceptFocus | Qt.WindowTransparentForInput
        visualParent: ambient.foldItem
        visible: false
        mainItem: Item {
            width: movedHintFace.width
            height: movedHintFace.height + 4
            Rectangle {
                id: movedHintFace
                width: movedHintWords.width + 16
                height: movedHintWords.height + 8
                radius: 8
                color: tone.keyFill
                border.width: 1
                border.color: tone.wash(0.14)
                Column {
                    id: movedHintWords
                    anchors.centerIn: parent
                    Text {
                        width: Math.min(implicitWidth, Letters.room(260))
                        textFormat: Text.PlainText
                        text: ambient.movedWhole
                        color: tone.text
                        elide: Text.ElideRight
                        font.pixelSize: Letters.size(12)
                        font.weight: Font.DemiBold
                    }
                    Text {
                        width: Math.min(implicitWidth, Letters.room(260))
                        visible: text !== ""
                        textFormat: Text.PlainText
                        text: ambient.movedDetailWhole
                        color: tone.text
                        opacity: 0.66
                        elide: Text.ElideRight
                        font.pixelSize: Letters.size(12)
                    }
                }
            }
        }
    }

    // A slide from the dot: press it and move away from the dot's edge,
    // right, or left where the dot sits at the end, and Search's doors,
    // Apps, Files, Notes and the Helpers, line up in the band; the one under the
    // finger or pointer is chosen and opens when it lets go. Held still,
    // the doors come up as well, to look before choosing. Let go back on the
    // dot opens nothing. A panel down a side of the screen keeps the tap.
    readonly property bool canScrub: !vertical
    property bool scrubbing: false
    property string scrubChoice: ""
    readonly property int holdMs: 300

    // While a slide is on, the dot opens into its ring as Search's does and
    // holds the mark of the door chosen, or the new small dot while none is.
    readonly property bool dotOpen: Plasmoid.launcherActive || scrubbing
    readonly property string dotMode: scrubbing ? scrubChoice : Plasmoid.launcherMode

    function beginScrub() {
        if (scrubbing || !canScrub) return;
        if (island) island.dismiss();
        scrubChoice = "";
        dotAt = launcherButton.mapToItem(root, 0, 0).x;
        scrubbing = true;
    }
    function endScrub() {
        scrubbing = false;
        scrubChoice = "";
    }
    // The door at a point on the dot's own item: none over the dot itself,
    // otherwise the one nearest, so the gaps between doors and the space past
    // the last keep a choice.
    function doorAt(x) {
        const local = pearlDoors.mapFromItem(launcherButton, x, 0).x;
        if (launcherAtEnd ? x >= 0 : x < launcherButton.width) return "";
        let chosen = "";
        let distance = Infinity;
        for (let i = 0; i < pearlDoorsRepeater.count; ++i) {
            const door = pearlDoorsRepeater.itemAt(i);
            if (!door) continue;
            const away = local < door.x ? door.x - local
                : local > door.x + door.width ? local - door.x - door.width : 0;
            if (away < distance) {
                distance = away;
                chosen = door.door;
            }
        }
        return chosen;
    }

    Row {
        id: pearlDoors
        objectName: "tettegouche-pearl-doors"
        x: root.launcherAtEnd ? (root.dotPlace ? root.dotAt : root.width - root.dotWidth) - 2 - width
            : (root.dotPlace ? root.dotAt : 0) + launcherButton.width + 2
        anchors.verticalCenter: parent.verticalCenter
        // The first door sits nearest the dot, whichever side that is.
        layoutDirection: root.launcherAtEnd ? Qt.RightToLeft : Qt.LeftToRight
        spacing: 6
        visible: root.canScrub && opacity > 0
        opacity: root.scrubbing ? 1 : 0
        Behavior on opacity {
            enabled: root.animateIndicator
            NumberAnimation { duration: root.ms(140); easing.type: Easing.OutCubic }
        }
        Repeater {
            id: pearlDoorsRepeater
            model: Plasmoid.pearlDoors
            delegate: Item {
                id: doorItem
                required property string modelData
                required property int index
                readonly property string door: modelData
                readonly property bool chosen: root.scrubChoice === door
                objectName: "tettegouche-pearl-door-" + door
                width: doorLabel.implicitWidth + 28
                height: 30
                Accessible.role: Accessible.Button
                Accessible.name: doorLabel.text
                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    // Raised keys; the door under the finger is the chosen key.
                    color: "transparent"
                    KeyFace {
                        anchors.fill: parent
                        colors: tone
                        chosen: doorItem.chosen
                    }
                    scale: doorItem.chosen ? 1.06 : 1
                    // Each door arrives a moment after the one before it.
                    opacity: root.scrubbing ? 1 : 0
                    Behavior on scale {
                        enabled: root.animateIndicator
                        NumberAnimation { duration: root.ms(120); easing.type: Easing.OutCubic }
                    }
                    Behavior on opacity {
                        enabled: root.animateIndicator
                        SequentialAnimation {
                            PauseAnimation { duration: root.scrubbing ? root.ms(30) * doorItem.index : 0 }
                            NumberAnimation { duration: root.ms(120); easing.type: Easing.OutCubic }
                        }
                    }
                    // Words alone, as on Search's own pills; the mark of the
                    // door chosen shows in the dot's ring instead.
                    Text {
                        id: doorLabel
                        anchors.centerIn: parent
                        textFormat: Text.PlainText
                        text: doorItem.door === "apps" ? i18n("Apps")
                            : doorItem.door === "files" ? i18n("Files")
                            : doorItem.door === "helpers" ? (Plasmoid.askOffered ? i18n("Ask") : i18n("Helpers")) : i18n("Notes")
                        color: tone.text
                        opacity: doorItem.chosen ? 1 : 0.72
                        font.pixelSize: Letters.within(14, 30)
                        font.weight: Font.DemiBold
                        Behavior on opacity {
                            enabled: root.animateIndicator
                            NumberAnimation { duration: root.ms(90) }
                        }
                    }
                }
            }
        }
    }

    // Search by voice, one tap (docs/VOICE.md): beside the dot, between it and
    // the islands, and out of the way while a slide from the dot is on.
    VoicePearl {
        id: voicePearl
        objectName: "tettegouche-voice-pearl"
        visible: root.hasVoice
        colors: tone
        voice: Plasmoid.voice
        atEnd: root.launcherAtEnd
        place: root.voicePlace
        x: root.launcherAtEnd ? root.width - root.dotWidth - width : root.dotWidth
        height: parent.height
        room: Math.max(0, root.width - root.dotWidth)
        roomy: root.besideDot || !root.showAmbient
        animated: root.animateIndicator
        opacity: root.scrubbing ? 0 : 1
        enabled: !root.scrubbing
        Behavior on opacity {
            enabled: root.animateIndicator
            NumberAnimation { duration: root.ms(140); easing.type: Easing.OutCubic }
        }
        onTapped: {
            if (root.island) root.island.dismiss();
            if (!root.voiceKeys) Plasmoid.keepWindowInUse();
            root.voiceKeys = Plasmoid.voice.tap();
        }
        // The keys come to the panel while it listens, so Esc forgets what is
        // said. They go back to where they were as it ends.
        onListeningChanged: if (!listening) root.voiceKeys = false
    }
    property bool voiceKeys: false
    onVoiceKeysChanged: {
        if (holdingKeys) return;
        Plasmoid.status = voiceKeys ? PlasmaCore.Types.AcceptingInputStatus : PlasmaCore.Types.ActiveStatus;
        if (!voiceKeys) {
            voicePearl.key.focus = false;
            if (root.Window.window && root.Window.window.active) Plasmoid.returnToWindow();
            return;
        }
        voicePearl.key.forceActiveFocus(Qt.ShortcutFocusReason);
        Qt.callLater(() => { if (root.voiceKeys) voicePearl.key.forceActiveFocus(Qt.ShortcutFocusReason); });
        if (root.Window.window) root.Window.window.requestActivate();
    }
    Connections {
        target: root.Window.window
        enabled: root.voiceKeys
        // Another window is being used: what is said there is not for Search.
        function onActiveChanged() {
            if (!root.Window.window) return;
            if (root.Window.window.active) voicePearl.key.forceActiveFocus(Qt.ShortcutFocusReason);
            else Plasmoid.voice.forget();
        }
    }
    onHasVoiceChanged: if (!hasVoice) Plasmoid.voice.forget()

    // The island opens on a surface of its own over the whole display, grown
    // from where it sits in the band; the band's own island steps aside
    // until it closes.
    Component {
        id: islandComponent
        AmbientIsland {}
    }

    // The quick actions the settings leave out, as Search's row names them.
    readonly property var quickLeftOut: ["Reminder", "Note", "KeepAwake", "DoNotDisturb", "Bluetooth"]
        .filter(kind => Plasmoid.configuration["quickAction" + kind] === false)
        .map(kind => kind.charAt(0).toLowerCase() + kind.slice(1))

    function openIsland(kind) {
        // One open: asked again, it turns to what is asked for. One that
        // never opened, or is on its way out, is let go, and a new one opens:
        // a card asked for always shows.
        if (island && island.expanded && island.visible) {
            island.kind = kind;
            island.requestActivate();
            return;
        }
        if (island) {
            const stale = island;
            island = null;
            stale.letGo();
        }
        // Layouts grows from the band whether or not its islands show: from
        // the dot where they don't.
        const inBand = ambient.visible;
        const from = inBand ? ambient.islandFor(kind) : launcherButton;
        const side = Plasmoid.screenRect(inBand ? ambient : root);
        const opened = islandComponent.createObject(null, {
            surface: ambient,
            layouts: Plasmoid,
            quickNote: Plasmoid.quickNote || null,
            quickLeftOut: root.quickLeftOut,
            kind: kind,
            start: Plasmoid.screenRect(from),
            sideLeft: side.x,
            sideRight: side.x + side.width,
            sideTop: side.y,
        });
        if (!opened) return;
        // Held from the start, so a surface that fails to open is closed
        // rather than left for the collector.
        island = opened;
        opened.closed.connect(() => {
            // One let go while a new one opened leaves the band to the new one.
            if (root.island === opened || root.island === null) {
                ambient.opened = false;
                ambient.chosenPlayer = "";
            }
            if (root.island === opened) root.island = null;
            opened.destroy();
        });
        opened.frameSwapped.connect(function stepAside() {
            opened.frameSwapped.disconnect(stepAside);
            if (root.island === opened) ambient.opened = true;
        });
        if (!Plasmoid.prepareIslandSurface(opened, inBand ? ambient : root)) {
            island = null;
            opened.destroy();
            return;
        }
        opened.show();
        opened.requestActivate();
    }

    Item {
        id: launcherButton
        objectName: "tettegouche-launcher-button"
        parent: root.dotPlace || root
        x: root.dotPlace ? (parent.width - width) / 2 : root.launcherAtEnd ? parent.width - width : 0
        height: parent ? parent.height : 0
        width: root.hasLauncher ? 44 : 0
        visible: root.hasLauncher
        activeFocusOnTab: root.hasLauncher
        Accessible.name: i18nc("@action:button %1 is the widget's name", "Open %1", Plasmoid.productName)
        Accessible.role: Accessible.Button
        Accessible.onPressAction: Plasmoid.launch(Plasmoid.configuration.useKadunce)
        // Typed straight after Search's key, before Search has the keys: each
        // letter goes on to Search's field, Space and Return too, so none
        // closes the Search that is opening.
        Keys.onPressed: event => {
            if (!root.holdingKeys) return;
            // Backspace goes too, as a typo is fixed mid-word. Esc is left to
            // the panel; every other key is held back, so none moves focus
            // about the panel while Search opens.
            if (event.key === Qt.Key_Escape) return;
            event.accepted = true;
            const plain = !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier));
            if (!plain) return;
            if (event.key === Qt.Key_Backspace) Plasmoid.carryTyped("\b");
            else if (event.text.length > 0 && event.text.charCodeAt(0) >= 32 && event.text.charCodeAt(0) !== 127)
                Plasmoid.carryTyped(event.text);
        }
        Keys.onReturnPressed: Plasmoid.launch(Plasmoid.configuration.useKadunce)
        Keys.onEnterPressed: Plasmoid.launch(Plasmoid.configuration.useKadunce)
        Keys.onSpacePressed: Plasmoid.launch(Plasmoid.configuration.useKadunce)

        // The magnifier's open state: a thin ring that ripples out once and
        // stays while Search is up. The pearl shows open on itself instead.
        Rectangle {
            objectName: "tettegouche-launcher-active-ring"
            anchors.centerIn: parent
            width: 36
            height: width
            radius: width / 2
            color: "transparent"
            border.color: tone.text
            border.width: 1
            visible: root.magnifier
            scale: Plasmoid.launcherActive ? 1 : launcherDimple.width / width
            opacity: Plasmoid.launcherActive ? 0.85 : 0

            Behavior on scale {
                enabled: root.animateIndicator
                NumberAnimation { duration: root.ms(360); easing.type: Easing.OutCubic }
            }
            Behavior on opacity {
                enabled: root.animateIndicator
                NumberAnimation { duration: root.ms(180); easing.type: Easing.OutCubic }
            }
        }

        // The Tette Dot is the same Ghost White pearl on every Plasma style.
        // While Search is up its middle clears into a ring holding the mode
        // Search shows, or a new small dot on Search's first screen, and the ring turns while an application is on its way.
        Item {
            id: launcherDimple
            objectName: "tettegouche-launcher-dimple"
            anchors.centerIn: parent
            width: 20
            height: 20
            visible: !root.magnifier
            scale: launcherHover.hovered ? 1.06 : 1

            Behavior on scale {
                enabled: root.animateIndicator
                NumberAnimation { duration: root.ms(140); easing.type: Easing.OutCubic }
            }

            DotMark {
                id: launcherDot
                objectName: "tettegouche-launcher-dot"
                anchors.centerIn: parent
                openness: root.dotOpen ? 1 : 0
                loading: Plasmoid.launcherActive && Plasmoid.launcherLoading && !root.scrubbing
                turnMs: root.ms(1000)
                seed: root.dotMode === ""
                speed: root.ms(1000) / 1000

                Behavior on openness {
                    enabled: root.animateIndicator
                    NumberAnimation { duration: root.ms(360); easing.type: Easing.OutCubic }
                }

                // Apps: four squares, as on the slide's door.
                Grid {
                    objectName: "tettegouche-launcher-dot-apps"
                    anchors.centerIn: parent
                    visible: root.dotMode === "apps"
                    columns: 2
                    spacing: 2
                    Repeater {
                        model: 4
                        Rectangle {
                            width: 5
                            height: 5
                            radius: 1
                            color: "#F8F8FF"
                        }
                    }
                }
                SuiteIcon {
                    objectName: "tettegouche-launcher-dot-glyph"
                    anchors.centerIn: parent
                    // An open folder carries its weight on the left; half a pixel
                    // right sets it in the middle of the ring to the eye.
                    anchors.horizontalCenterOffset: root.dotMode === "files" ? 0.5 : 0
                    visible: root.dotMode === "files" || root.dotMode === "notes"
                        || root.dotMode === "helpers"
                    glyph: root.dotMode === "notes" ? "notes"
                        : root.dotMode === "helpers" ? "sparkles" : "folder-open"
                    ink: "#F8F8FF"
                    width: 12
                    height: 12
                }
            }
        }

        // The magnifier look: Lucide's search mark, a stroke in the dot's own
        // Ghost White, drawn in the dot's 20 px square and nothing more. Its
        // ring and handle are rounded rectangles, which the scene graph
        // smooths at any scale, where a stroked path showed stepped edges.
        Item {
            id: launcherMagnifier
            objectName: "tettegouche-launcher-magnifier"
            // Lucide's 24 px drawing and its 2 px stroke, at the dot's size.
            readonly property real unit: width / 24
            anchors.centerIn: parent
            width: launcherDimple.width
            height: launcherDimple.height
            visible: root.magnifier
            scale: launcherDimple.scale

            // The ring: centred at 11, 11, radius 8, to the stroke's middle.
            Rectangle {
                x: 2 * launcherMagnifier.unit
                y: 2 * launcherMagnifier.unit
                width: 18 * launcherMagnifier.unit
                height: width
                radius: width / 2
                color: "transparent"
                border.width: 2 * launcherMagnifier.unit
                border.color: "#F8F8FF"
                antialiasing: true
            }
            // The handle: 16.66, 16.66 to 21, 21, with round ends.
            Rectangle {
                readonly property real length: (Math.SQRT2 * 4.34 + 2) * launcherMagnifier.unit
                x: 18.83 * launcherMagnifier.unit - width / 2
                y: 18.83 * launcherMagnifier.unit - height / 2
                width: 2 * launcherMagnifier.unit
                height: length
                radius: width / 2
                rotation: -45
                color: "#F8F8FF"
                antialiasing: true
            }
        }

        HoverHandler { id: launcherHover }
        // A tap opens Search; a slide or a hold brings the doors (above).
        // The press stays the dot's until it lets go, wherever it travels.
        MouseArea {
            id: pearlPress
            objectName: "tettegouche-launcher-press"
            anchors.fill: parent
            preventStealing: true
            property real pressX: 0
            onPressed: mouse => {
                pressX = mouse.x;
                root.endScrub();
                if (!root.canScrub) return;
                Plasmoid.refreshPearlDoors();
                if (!root.canScrub) return;
                pearlHold.restart();
            }
            onPositionChanged: mouse => {
                if (!root.canScrub) return;
                const away = root.launcherAtEnd ? pressX - mouse.x : mouse.x - pressX;
                if (!root.scrubbing && away > Qt.styleHints.startDragDistance) {
                    pearlHold.stop();
                    root.beginScrub();
                }
                if (root.scrubbing) root.scrubChoice = root.doorAt(mouse.x);
            }
            onReleased: mouse => {
                pearlHold.stop();
                if (root.scrubbing) {
                    const chosen = root.scrubChoice;
                    root.endScrub();
                    if (chosen) Plasmoid.openDoor(chosen);
                    return;
                }
                if (mouse.x >= 0 && mouse.x <= width && mouse.y >= 0 && mouse.y <= height)
                    Plasmoid.launch(Plasmoid.configuration.useKadunce);
            }
            onCanceled: {
                pearlHold.stop();
                root.endScrub();
            }
            Timer {
                id: pearlHold
                interval: root.holdMs
                onTriggered: root.beginScrub()
            }
        }
    }
}
