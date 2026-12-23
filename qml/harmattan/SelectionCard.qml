// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// The Send page's "Selection" card, shown once something was picked: title
// with a close (clear) button, count and total size, the items as tiles, and
// Edit / Add buttons.
Rectangle {
    id: root

    signal editClicked
    signal addClicked

    height: column.height + 2 * ui.paddingMedium
    radius: 8
    color: ui.cardColor

    Column {
        id: column
        x: 12
        y: ui.paddingMedium
        width: parent.width - 24
        spacing: ui.paddingSmall

        Item {
            width: parent.width
            height: closeButton.height

            Column {
                anchors { left: parent.left; right: closeButton.left; verticalCenter: parent.verticalCenter }
                Label {
                    width: parent.width
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font.bold: true
                    text: i18n.t("sendTab.selection.title") + i18n.rev
                }
                Label {
                    width: parent.width
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font.pixelSize: ui.fontSmall
                    color: ui.mutedColor
                    text: i18n.t("sendTab.selection.files", { files: selection.count }) + " · "
                          + i18n.t("sendTab.selection.size", { size: selection.totalSizeText }) + i18n.rev
                }
            }
            IconButton {
                id: closeButton
                anchors.right: parent.right
                icon: "close"
                onClicked: selection.clear()
            }
        }

        ListView {
            id: tiles
            width: parent.width
            height: ui.tileSize
            orientation: ListView.Horizontal
            spacing: ui.paddingMedium
            clip: true
            model: selection
            // Follow newly added items.
            onCountChanged: positionViewAtEnd()
            delegate: SelectionTile { kind: model.kind }
        }

        Item { width: 1; height: ui.paddingSmall }

        Row {
            id: buttonRow
            width: parent.width
            spacing: 12

            ActionButton {
                width: (buttonRow.width - buttonRow.spacing) / 2
                icon: "edit"
                label: i18n.t("general.edit") + i18n.rev
                onClicked: root.editClicked()
            }
            ActionButton {
                width: (buttonRow.width - buttonRow.spacing) / 2
                label: "+ " + i18n.t("general.add") + i18n.rev
                onClicked: root.addClicked()
            }
        }
    }
}
