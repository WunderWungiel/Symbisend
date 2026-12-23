// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Section title: accent-coloured text with a thin rule below.
Item {
    id: root

    property alias text: label.text

    width: parent ? parent.width : 0
    height: visible ? label.y + label.height + ui.paddingMedium : 0

    Label {
        id: label
        anchors {
            left: parent.left; right: parent.right
            leftMargin: ui.paddingLarge; rightMargin: ui.paddingLarge
        }
        y: 24
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        font { pixelSize: 22; bold: true }
        color: ui.accentColor
    }
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: ui.accentColor
        opacity: 0.6
    }
}
