// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common/utils.js" as Utils

// The favourite devices (the `favorites` model), opened with the heart
// button on the Send page. Each row shows the name and address; tapping it
// sends the selection there, like the official app. The row's buttons edit the
// favourite (FavoriteSheet) and remove it after asking; the toolbar's Add
// button adds a device by its address.
Page {
    id: page

    // A row was tapped and the page is closing; main.qml passes it on to the
    // Send page, which shows the transfer.
    signal sendRequested(string fingerprint)

    function sendTo(fingerprint) {
        if (selection.count === 0) {
            picker.showInfo(i18n.t("dialogs.noFiles.content"))
            return
        }
        page.pageStack.pop()
        page.sendRequested(fingerprint)
    }

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
        ToolIcon {
            platformIconId: enabled ? "toolbar-add" : "toolbar-add-dimmed"
            enabled: !favouriteSheet.lookingUp
            onClicked: favouriteSheet.openNew()
        }
    }

    PageHeader {
        id: header
        text: i18n.t("dialogs.favoriteDialog.title") + i18n.rev

        // The new favourite's address is being asked who is there.
        BusyIndicator {
            visible: favouriteSheet.lookingUp
            running: visible
            platformStyle: BusyIndicatorStyle { inverted: true }
        }
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        model: favorites
        // The sheet is still in use: its fields go into the new favourite.
        enabled: !favouriteSheet.lookingUp

        delegate: RowItem {
            width: list.width
            onClicked: page.sendTo(model.fingerprint)

            Column {
                anchors {
                    left: parent.left; leftMargin: ui.paddingLarge
                    right: editButton.left; rightMargin: ui.paddingSmall
                    verticalCenter: parent.verticalCenter
                }

                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font.bold: true
                    text: model.alias
                }
                Label {
                    width: parent.width
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font.pixelSize: ui.fontSmall
                    color: ui.mutedColor
                    text: model.ip + ":" + model.port
                }
            }
            IconButton {
                id: editButton
                anchors { right: deleteButton.left; verticalCenter: parent.verticalCenter }
                icon: "edit"
                onClicked: favouriteSheet.openEdit(favorites.favorite(model.fingerprint))
            }
            IconButton {
                id: deleteButton
                anchors { right: parent.right; rightMargin: ui.paddingMedium; verticalCenter: parent.verticalCenter }
                themeIcon: "toolbar-delete"
                onClicked: removeDialog.openFor(model.fingerprint, model.alias)
            }
        }
    }

    Label {
        anchors.centerIn: list
        width: parent.width - 2 * ui.paddingLarge
        horizontalAlignment: Text.AlignHCenter
        visible: favorites.count === 0
        color: ui.mutedColor
        text: i18n.t("dialogs.favoriteDialog.noFavorites") + i18n.rev
    }

    ScrollDecorator { flickableItem: list }

    // ------------------------------------------------ Dialogs
    FavoriteSheet { id: favouriteSheet }

    QueryDialog {
        id: removeDialog

        property string fingerprint

        function openFor(fp, alias) {
            fingerprint = fp
            message = Utils.autoText(i18n.t("dialogs.favoriteDeleteDialog.content", { name: alias }))
            open()
        }

        titleText: i18n.t("dialogs.favoriteDeleteDialog.title") + i18n.rev
        acceptButtonText: i18n.t("general.delete") + i18n.rev
        rejectButtonText: i18n.t("general.cancel") + i18n.rev
        onAccepted: favorites.remove(fingerprint)
    }
}
