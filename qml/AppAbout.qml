/* SPDX-License-Identifier: GPL-2.0-or-later */
import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import QtQuick.Controls as C
import QtQuick.Layouts

// About this app: which copy of an application this is. Its icon and name,
// then on a paper where it came from, its version, its size on disk and
// what updates it, as the package system says; then any other installed
// application of the same name, a tap away; then Uninstall this copy… and
// Done. Nothing here changes anything until a pill is pressed.
C.Dialog {
    id: about
    function ms(base) { return Math.max(1, Math.round(base * Math.max(0, Kirigami.Units.longDuration) / 200)) }
    KI18nContext {
        id: words
        translationDomain: "tettegouche"
    }
    // The catalog it reads from, and whether its Uninstall can be offered.
    property var catalog: null
    property string applicationId: ""
    property var facts: ({})
    property var details: ({})
    // Uninstall this copy… was pressed: the sheet's owner uninstalls it.
    signal uninstallRequested(string applicationId)

    function show(id) {
        applicationId = id
        facts = catalog ? catalog.about(id) : ({})
        details = ({})
        if (catalog) catalog.readAbout(id)
        open()
    }
    Connections {
        target: about.catalog
        function onAboutRead(id, read) {
            if (id === about.applicationId) about.details = read
        }
    }
    readonly property var others: facts.others || []

    modal: true
    dim: false
    focus: true
    anchors.centerIn: parent
    width: Math.min(460, parent ? parent.width - 48 : 460)
    padding: 24
    C.Overlay.modal: Item {}
    header: null

    contentItem: ColumnLayout {
        id: body
        spacing: 16
        SearchColors {
            id: tone
            theme: body.Kirigami.Theme
        }
        RowLayout {
            spacing: 16
            Kirigami.Icon {
                source: about.facts.icon || "application-x-executable"
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
            }
            ColumnLayout {
                spacing: 2
                Layout.fillWidth: true
                Text {
                    objectName: "app-about-name"
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: about.facts.name || ""
                    color: tone.text
                    font.pixelSize: Letters.size(22)
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                Text {
                    Layout.fillWidth: true
                    visible: text.length > 0
                    textFormat: Text.PlainText
                    text: about.facts.description || ""
                    color: tone.secondaryText
                    font.pixelSize: Letters.size(14)
                    elide: Text.ElideRight
                }
            }
        }
        // What the package system says, a line each; a fact it doesn't
        // know leaves its line out, and until it answers they read "…".
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: factList.implicitHeight
            radius: 8
            color: tone.sheet
            Column {
                id: factList
                width: parent.width
                Fact { objectName: "app-about-source"; label: words.i18n("Installed from"); value: about.facts.source || "" }
                Fact { objectName: "app-about-version"; label: words.i18n("Version"); value: about.details.version === undefined ? "…" : about.details.version }
                Fact { objectName: "app-about-size"; label: words.i18n("Size on disk"); value: about.details.size === undefined ? "…" : about.details.size }
                Fact { objectName: "app-about-updates"; label: words.i18n("Updates through"); value: about.details.updates === undefined ? "…" : about.details.updates }
            }
        }
        ColumnLayout {
            visible: about.others.length > 0
            spacing: 8
            Layout.fillWidth: true
            Text {
                textFormat: Text.PlainText
                text: words.i18n("Also installed")
                color: tone.secondaryText
                font.pixelSize: Letters.size(13)
                font.weight: Font.DemiBold
            }
            Repeater {
                model: about.others
                delegate: C.ItemDelegate {
                    id: other
                    required property var modelData
                    objectName: "app-about-other"
                    Layout.fillWidth: true
                    implicitHeight: Letters.room(56)
                    hoverEnabled: true
                    Accessible.name: words.i18n("About %1, %2", modelData.name, modelData.source)
                    onClicked: about.show(modelData.applicationId)
                    background: Rectangle {
                        radius: 8
                        color: other.down ? tone.controlPressed : other.hovered ? tone.controlHover : tone.sheet
                    }
                    contentItem: RowLayout {
                        spacing: 12
                        Kirigami.Icon {
                            source: other.modelData.icon || "application-x-executable"
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                        }
                        ColumnLayout {
                            spacing: 0
                            Layout.fillWidth: true
                            Text { textFormat: Text.PlainText; text: other.modelData.name; color: tone.text; font.pixelSize: Letters.size(15); font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text { textFormat: Text.PlainText; text: other.modelData.source; color: tone.secondaryText; font.pixelSize: Letters.size(13); elide: Text.ElideRight; Layout.fillWidth: true }
                        }
                        SuiteIcon { glyph: "chevron-right"; width: 16; height: 16 }
                    }
                }
            }
        }
    }
    footer: RowLayout {
        spacing: 12
        Item { Layout.fillWidth: true }
        AboutPill {
            objectName: "app-about-uninstall"
            text: words.i18n("Uninstall this copy…")
            visible: {
                if (!about.catalog) return false
                about.catalog.softwareReady
                return about.catalog.canUninstallApplication(about.applicationId)
            }
            onClicked: {
                const id = about.applicationId
                about.close()
                about.uninstallRequested(id)
            }
        }
        AboutPill { objectName: "app-about-done"; text: words.i18n("Done"); strong: true; focus: true; onClicked: about.close() }
        Item { implicitWidth: 10 }
    }
    background: Rectangle {
        radius: 12
        color: tone.surface
        border.width: 1
        border.color: tone.outline
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: about.ms(120); easing.type: Easing.OutCubic }
    }

    component Fact: Item {
        property string label: ""
        property string value: ""
        width: parent ? parent.width : 0
        visible: value.length > 0
        height: visible ? 48 : 0
        Accessible.role: Accessible.StaticText
        Accessible.name: label + ": " + value
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: parent.label
            color: tone.secondaryText
            font.pixelSize: Letters.size(15)
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.6
            horizontalAlignment: Text.AlignRight
            textFormat: Text.PlainText
            text: parent.value
            color: tone.text
            font.pixelSize: Letters.size(15)
            font.weight: Font.DemiBold
            elide: Text.ElideMiddle
        }
    }
    component AboutPill: C.Button {
        id: pill
        property bool strong: false
        hoverEnabled: true
        implicitHeight: 44
        Layout.bottomMargin: 20
        leftPadding: 20; rightPadding: 20
        contentItem: Text {
            textFormat: Text.PlainText
            text: pill.text
            color: pill.strong ? tone.textOnInk : tone.text
            font.pixelSize: Letters.size(15)
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: height / 2
            color: pill.strong ? (pill.down ? tone.lightPressed : tone.ink)
                : pill.down ? tone.controlPressed : pill.hovered ? tone.controlHover : tone.control
            border.width: pill.visualFocus ? 1 : 0
            border.color: tone.text
        }
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
    }
}
