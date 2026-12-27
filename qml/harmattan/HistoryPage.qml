// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common/utils.js" as Utils

// History of received files and messages (the `history` model), like
// LocalSend's history page. Tapping a file opens it in the phone's app for it,
// tapping a text message shows it on ReceivedTextPage; the three dots button
// of an entry opens a menu. Open folder and Clear are in the toolbar.
Page {
    id: page

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
        ToolIcon {
            platformIconId: "toolbar-directory"
            visible: history.canOpenFolder
            onClicked: {
                if (!history.openFolder(settings.downloadFolder))
                    openFolderFailedDialog.open()
            }
        }
        ToolIcon {
            platformIconId: enabled ? "toolbar-delete" : "toolbar-delete-dimmed"
            enabled: history.count > 0
            onClicked: clearDialog.open()
        }
    }

    PageHeader {
        id: header
        text: i18n.t("receiveHistoryPage.title") + i18n.rev
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        model: history

        delegate: RowItem {
            id: row
            width: list.width
            height: 88

            property bool isText: model.kind == "text"

            function openEntry() {
                if (isText)
                    page.pageStack.push(Qt.resolvedUrl("ReceivedTextPage.qml"),
                                        { text: model.text, senderAlias: model.senderAlias })
                else if (!history.openFile(index))
                    openFailedDialog.openFor(model.fileName)
            }

            function showInformation() {
                var lines = []
                if (!isText) {
                    lines.push(i18n.t("dialogs.fileInfo.fileName") + " " + model.fileName)
                    lines.push(i18n.t("dialogs.fileInfo.path") + " " + model.path)
                }
                lines.push(i18n.t("dialogs.fileInfo.size") + " " + model.sizeText)
                lines.push(i18n.t("dialogs.fileInfo.sender") + " " + model.senderAlias)
                lines.push(i18n.t("dialogs.fileInfo.time") + " " + model.timeText)
                infoDialog.openWith(isText ? i18n.t("receiveHistoryPage.entryActions.info")
                                           : i18n.t("dialogs.fileInfo.title"), lines.join("\n"))
            }

            onClicked: openEntry()

            SelectionTile {
                id: tile
                anchors { left: parent.left; leftMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
                width: 64
                kind: model.kind
            }
            Column {
                anchors {
                    left: tile.right; leftMargin: 12
                    right: moreButton.left; rightMargin: ui.paddingSmall
                    verticalCenter: parent.verticalCenter
                }

                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    // Text messages: their first line, shortened (made in C++,
                    // so long messages aren't split or laid out here).
                    text: model.preview
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font.pixelSize: ui.fontSmall
                    color: ui.mutedColor
                    text: model.timeText + " - " + model.sizeText + " - " + model.senderAlias
                }
            }
            IconButton {
                id: moreButton
                anchors { right: parent.right; rightMargin: ui.paddingSmall; verticalCenter: parent.verticalCenter }
                icon: "more-vert"
                onClicked: {
                    // The menu acts on list.currentIndex/currentItem: ListView
                    // keeps them on this entry if a new one arrives meanwhile.
                    list.currentIndex = index
                    entryMenu.open()
                }
            }
        }
    }

    ScrollDecorator { flickableItem: list }

    Label {
        anchors.centerIn: list
        visible: history.count === 0
        color: ui.mutedColor
        text: i18n.t("receiveHistoryPage.empty") + i18n.rev
    }

    // ------------------------------------------------ Entry menu
    ContextMenu {
        id: entryMenu
        MenuLayout {
            MenuItem {
                text: i18n.t("receiveHistoryPage.entryActions.open") + i18n.rev
                // Tapping a message shows it; it has no file.
                visible: list.currentItem != null && !list.currentItem.isText
                onClicked: list.currentItem.openEntry()
            }
            MenuItem {
                text: i18n.t("receiveHistoryPage.entryActions.info") + i18n.rev
                onClicked: list.currentItem.showInformation()
            }
            MenuItem {
                text: i18n.t("receiveHistoryPage.entryActions.deleteFromHistory") + i18n.rev
                onClicked: history.removeEntry(list.currentIndex)
            }
        }
    }

    // ------------------------------------------------ Dialogs
    BaseDialog {
        id: infoDialog

        function openWith(title, text) {
            titleText = title
            infoLabel.text = text
            show()
        }

        closeOnTapOutside: true

        Flickable {
            id: infoFlickable
            width: parent.width
            height: Math.min(infoLabel.paintedHeight, ui.landscape ? 200 : 480)
            contentWidth: width
            contentHeight: infoLabel.paintedHeight
            flickableDirection: Flickable.VerticalFlick
            interactive: contentHeight > height
            clip: true

            DialogLabel {
                id: infoLabel
                width: infoFlickable.width
                horizontalAlignment: Text.AlignLeft
                // Long paths.
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            }
        }

        buttonItems: ActionButton {
            onDark: true
            label: i18n.t("general.close") + i18n.rev
            onClicked: infoDialog.hide()
        }
    }

    QueryDialog {
        id: openFailedDialog
        property string fileName: ""
        function openFor(name) { fileName = name; open() }
        titleText: i18n.t("dialogs.cannotOpenFile.title") + i18n.rev
        message: Utils.autoText(i18n.t("dialogs.cannotOpenFile.content", { file: fileName })) + i18n.rev
        acceptButtonText: i18n.t("general.close") + i18n.rev
    }

    QueryDialog {
        id: openFolderFailedDialog
        titleText: i18n.t("symbisend.history.cannotOpenFolder") + i18n.rev
        message: i18n.t("symbisend.history.cannotOpenFolderContent", { folder: settings.downloadFolder }) + i18n.rev
        acceptButtonText: i18n.t("general.close") + i18n.rev
    }

    // Like the official app: confirm first. Only the list is cleared, the
    // received files stay.
    QueryDialog {
        id: clearDialog
        titleText: i18n.t("dialogs.historyClearDialog.title") + i18n.rev
        message: i18n.t("dialogs.historyClearDialog.content") + i18n.rev
        acceptButtonText: i18n.t("general.delete") + i18n.rev
        rejectButtonText: i18n.t("general.cancel") + i18n.rev
        onAccepted: history.clear()
    }
}
