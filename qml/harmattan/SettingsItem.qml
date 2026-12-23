// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// One settings row: a title, an optional value or description below it, and
// optional controls on the right, given as child items:
//
//   SettingsItem {
//       title: "Server"; subTitle: "Running"
//       IconButton { themeIcon: "toolbar-refresh" }
//   }
RowItem {
    id: root

    property string title
    property string subTitle
    default property alias controls: controlRow.data

    height: Math.max(ui.rowHeight, texts.height + 2 * ui.paddingMedium)

    // Named, as children of the root would go to the default property above.
    contents: [
        Column {
            id: texts
            anchors {
                left: parent.left; leftMargin: ui.paddingLarge
                right: controlRow.left; rightMargin: ui.paddingMedium
                verticalCenter: parent.verticalCenter
            }
            Label {
                width: parent.width
                maximumLineCount: 2
                elide: Text.ElideRight
                font.bold: true
                text: root.title
            }
            Label {
                width: parent.width
                visible: text != ""
                maximumLineCount: 2
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                elide: Text.ElideRight
                font.pixelSize: ui.fontSmall
                color: ui.mutedColor
                text: root.subTitle
            }
        },
        Row {
            id: controlRow
            anchors { right: parent.right; rightMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
            spacing: ui.paddingMedium
        }
    ]
}
