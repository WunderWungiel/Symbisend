// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// The coloured title bar at the top of a page. Child items (IconButtons) go to
// its right side.
Rectangle {
    id: root

    property alias text: label.text
    property alias elide: label.elide
    default property alias controls: controlRow.data

    anchors { left: parent.left; right: parent.right; top: parent.top }
    // Above lists that scroll below it.
    z: 1
    height: ui.landscape ? 56 : 72
    color: ui.headerColor

    Label {
        id: label
        // Device and folder names come from other devices.
        textFormat: Text.PlainText
        anchors {
            left: parent.left; leftMargin: ui.paddingLarge
            right: controlRow.left; rightMargin: ui.paddingMedium
            verticalCenter: parent.verticalCenter
        }
        color: "white"
        font.pixelSize: ui.fontLarge
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
    }
    Row {
        id: controlRow
        anchors { right: parent.right; rightMargin: ui.paddingSmall; verticalCenter: parent.verticalCenter }
    }
}
