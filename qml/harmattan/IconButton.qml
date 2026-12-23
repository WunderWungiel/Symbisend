// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1

// A flat button with only an icon: `icon` is one of our own SVGs ("edit"),
// `themeIcon` one of the phone's ("toolbar-refresh").
Item {
    id: root

    property string icon
    property string themeIcon
    // On a coloured header or in a dialog: white in both themes.
    property bool onDark: false

    signal clicked

    width: 60
    height: 56
    opacity: enabled ? 1.0 : 0.35

    Rectangle {
        anchors.fill: parent
        radius: 8
        visible: mouse.pressed
        color: root.onDark ? "#40ffffff" : ui.pressedColor
    }
    // An SVG needs its size, a theme icon has one.
    Image {
        anchors.centerIn: parent
        visible: root.icon != ""
        sourceSize { width: ui.iconSmall; height: ui.iconSmall }
        source: root.icon != "" ? ui.icon(root.icon, root.onDark) : ""
    }
    Image {
        anchors.centerIn: parent
        visible: root.themeIcon != ""
        source: root.themeIcon != "" ? ui.themeIcon(root.themeIcon, root.onDark) : ""
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        onClicked: root.clicked()
    }
}
