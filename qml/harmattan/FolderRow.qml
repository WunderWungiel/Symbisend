// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// One folder or file in FileBrowserPage and FolderPickerPage. A child item (a
// CheckBox) goes to its right side; a folder has an arrow there.
RowItem {
    id: root

    property bool isDir: false
    property string name
    property string details
    default property alias controls: controlRow.data

    // Named, as children of the root would go to the default property above.
    contents: [
        Image {
            id: icon
            anchors { left: parent.left; leftMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
            sourceSize { width: ui.iconMedium; height: ui.iconMedium }
            source: ui.icon(root.isDir ? "send-folder" : "send-file")
        },
        Column {
            anchors {
                left: icon.right; leftMargin: ui.paddingLarge
                right: controlRow.left; rightMargin: ui.paddingMedium
                verticalCenter: parent.verticalCenter
            }
            Label {
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                text: root.name
            }
            Label {
                width: parent.width
                visible: text != ""
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.pixelSize: ui.fontSmall
                color: ui.mutedColor
                text: root.details
            }
        },
        Row {
            id: controlRow
            anchors { right: parent.right; rightMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
        },
        Image {
            anchors { right: parent.right; rightMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
            visible: root.isDir
            source: "image://theme/icon-m-common-drilldown-arrow" + (ui.dark ? "-inverse" : "")
        }
    ]
}
