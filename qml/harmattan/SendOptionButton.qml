// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// One of the "what to send" buttons on the Send page: an icon above a short
// label, like LocalSend's selection cards.
Button {
    id: root

    property string label
    property string icon

    height: content.height + 2 * 12

    Column {
        id: content
        anchors.centerIn: parent
        width: parent.width - 2 * ui.paddingSmall
        opacity: root.enabled ? 1.0 : 0.4
        spacing: ui.paddingSmall

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 36
            height: 36
            sourceSize { width: 36; height: 36 }
            source: ui.icon(root.icon)
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            font.pixelSize: 18
            text: root.label
        }
    }
}
