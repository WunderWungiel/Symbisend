// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1

// A list row that lights up while pressed. Child items are drawn, and get
// their taps, above the row's own MouseArea.
Item {
    id: root

    default property alias contents: contentItem.data
    property alias tappable: mouse.enabled

    signal clicked

    width: parent ? parent.width : 0
    height: ui.rowHeight

    Rectangle {
        anchors.fill: parent
        visible: mouse.pressed
        color: ui.pressedColor
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        onClicked: root.clicked()
    }
    Item {
        id: contentItem
        // Not anchors.fill: rows may take their height from their contents.
        width: root.width
        height: root.height
    }
}
