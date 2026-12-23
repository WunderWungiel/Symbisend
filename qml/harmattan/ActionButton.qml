// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// A framed button with an optional icon left of its label, both centred (the
// stock Button puts the icon at the edge, at its natural size).
Button {
    id: root

    property string label
    property string icon
    // In a dialog: the dark theme's button in both themes.
    property bool onDark: false

    platformStyle: ButtonStyle { inverted: root.onDark || ui.dark }

    Row {
        anchors.centerIn: parent
        spacing: ui.paddingMedium
        opacity: root.enabled ? 1.0 : 0.4

        Image {
            id: image
            anchors.verticalCenter: parent.verticalCenter
            visible: root.icon != ""
            width: visible ? 28 : 0
            height: 28
            sourceSize { width: 28; height: 28 }
            source: root.icon != "" ? ui.icon(root.icon, root.onDark) : ""
        }
        Label {
            id: text
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(measure.paintedWidth + 2,
                            root.width - 2 * ui.paddingMedium
                            - (image.visible ? image.width + ui.paddingMedium : 0))
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            font { pixelSize: 22; bold: true }
            color: root.onDark || ui.dark ? "white" : "black"
            text: root.label
        }
    }
    // The label's whole width: an elided Text only knows its own.
    Label {
        id: measure
        visible: false
        wrapMode: Text.NoWrap
        font: text.font
        text: root.label
    }
}
