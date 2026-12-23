// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1

// Sizes and colours for the whole UI. main.qml creates it as `ui`, which every
// file here can use (ids of main.qml are in scope for the pages it opens).
QtObject {
    // The MeeGo components follow theme.inverted, which main.qml sets from this.
    property bool dark: settings.theme != "light"

    property bool landscape: !window.inPortrait

    property color textColor: dark ? "#ffffff" : "#191919"
    property color mutedColor: dark ? "#9a9a9a" : "#6d6d6d"
    property color accentColor: dark ? "#4db6ac" : "#00796b"
    property color headerColor: "#00796b"
    property color warningColor: dark ? "#ff9800" : "#c75b00"
    property color pressedColor: dark ? "#33ffffff" : "#1f000000"
    property color cardColor: dark ? "#1affffff" : "#14000000"
    property color badgeColor: dark ? "#33ffffff" : "#1f000000"
    // Dialogs lie on a black overlay in both themes.
    property color dialogMutedColor: "#b0b0b0"
    property color dialogCardColor: "#26ffffff"

    property int paddingSmall: 4
    property int paddingMedium: 8
    property int paddingLarge: 16

    property int fontSmall: 20
    property int fontMedium: 24
    property int fontLarge: 28
    property int fontXLarge: 32

    property int iconSmall: 32
    property int iconMedium: 48
    property int tileSize: 72
    property int rowHeight: 80

    // Our own SVGs: "name" is white, "name-inverted" black.
    function icon(name, onDark) {
        return Qt.resolvedUrl("../common/images/" + name + (onDark || dark ? "" : "-inverted") + ".svg")
    }
    // The phone's theme icons, e.g. "toolbar-refresh".
    function themeIcon(name, onDark) {
        return "image://theme/icon-m-" + name + (onDark || dark ? "-white" : "")
    }
}
