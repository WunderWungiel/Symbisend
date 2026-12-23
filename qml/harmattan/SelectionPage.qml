// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Edit the selection, opened with the Selection card's Edit button. Like
// LocalSend's "selected files" page: every item with its size and a delete
// button; the toolbar's delete button removes all. Tapping a text message
// edits it. Closes itself once the selection is empty.
Page {
    id: page

    // Emptied here, or on SendTextPage (text cleared).
    function closeIfEmpty() {
        if (selection.count === 0 && status == PageStatus.Active)
            pageStack.pop()
    }
    onStatusChanged: closeIfEmpty()
    Connections {
        target: selection
        onCountChanged: page.closeIfEmpty()
    }

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
        ToolButton {
            text: i18n.t("selectedFilesPage.deleteAll") + i18n.rev
            onClicked: selection.clear()
        }
    }

    PageHeader {
        id: header
        text: i18n.t("sendTab.selection.title") + i18n.rev
    }

    CheckedSummary {
        id: summary
        anchors.top: header.bottom
        count: selection.count
        sizeText: selection.totalSizeText
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: summary.bottom; bottom: parent.bottom }
        clip: true
        model: selection

        delegate: RowItem {
            id: row

            property bool isText: model.kind == "text"

            width: list.width
            tappable: isText
            onClicked: page.pageStack.push(Qt.resolvedUrl("SendTextPage.qml"),
                                           { editIndex: index, initialText: model.text })

            SelectionTile {
                id: tile
                anchors { left: parent.left; leftMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
                width: 60
                kind: model.kind
            }
            Column {
                anchors {
                    left: tile.right; leftMargin: 12
                    right: deleteButton.left; rightMargin: ui.paddingSmall
                    verticalCenter: parent.verticalCenter
                }

                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    // Text messages: their first line. Folder contents show
                    // their path inside the folder.
                    text: row.isText ? model.text.split("\n")[0] : model.relativePath
                }
                Label {
                    width: parent.width
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font.pixelSize: ui.fontSmall
                    color: ui.mutedColor
                    text: row.isText ? i18n.t("symbisend.selection.textItem", { size: model.sizeText }) + i18n.rev
                                     : model.sizeText
                }
            }
            IconButton {
                id: deleteButton
                anchors { right: parent.right; rightMargin: ui.paddingMedium; verticalCenter: parent.verticalCenter }
                themeIcon: "toolbar-delete"
                onClicked: selection.remove(index)
            }
        }
    }

    ScrollDecorator { flickableItem: list }
}
