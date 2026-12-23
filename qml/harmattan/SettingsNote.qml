// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// A wrapped note between the rows of the Settings page.
Item {
    id: root

    property alias text: label.text
    property bool warning: false

    width: parent ? parent.width : 0
    height: visible ? label.height + 2 * ui.paddingMedium : 0

    Label {
        id: label
        anchors {
            left: parent.left; right: parent.right
            leftMargin: ui.paddingLarge; rightMargin: ui.paddingLarge
            verticalCenter: parent.verticalCenter
        }
        font.pixelSize: ui.fontSmall
        color: root.warning ? ui.warningColor : ui.mutedColor
    }
}
