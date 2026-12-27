// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common/utils.js" as Utils

// Details of one discovered device, opened with the Info button on the Send
// page. Modelled on LocalSend's DeviceDetailsPage: Favourite / Verify buttons,
// name / version / address, and the log of every time the device was
// confirmed.
Page {
    id: page

    property string fingerprint
    // Snapshot from peerModel.peer(); refreshed whenever the peer is
    // re-confirmed. Kept as is if the peer disappears from the list.
    property variant device: ({})

    // favorites.contains() is not a notifying property: refreshed below.
    property bool isFavourite: false

    function reload() {
        var d = peerModel.peer(fingerprint)
        if (d.fingerprint !== undefined)
            device = d
        isFavourite = favorites.contains(fingerprint)
    }

    onFingerprintChanged: reload()

    Connections {
        target: favorites
        onFavoritesChanged: {
            if (fingerprint == page.fingerprint)
                page.isFavourite = favorites.contains(page.fingerprint)
        }
    }
    Connections {
        target: peerModel
        onPeerChanged: {
            if (fingerprint == page.fingerprint)
                page.reload()
        }
    }

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
    }

    PageHeader {
        id: header
        text: i18n.t("deviceDetailsPage.title") + i18n.rev
    }

    Flickable {
        id: flick
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        contentWidth: width
        contentHeight: content.height + 2 * ui.paddingLarge
        flickableDirection: Flickable.VerticalFlick
        clip: true

        Column {
            id: content
            y: ui.paddingLarge
            width: flick.width
            spacing: ui.paddingLarge

            // ------------------------------------------------ Actions
            Row {
                id: actions
                x: ui.paddingLarge
                width: parent.width - 2 * ui.paddingLarge
                spacing: 12

                ActionButton {
                    width: (actions.width - 12) / 2
                    icon: page.isFavourite ? "favorite" : "favorite-border"
                    label: i18n.t("deviceDetailsPage.favorite") + i18n.rev
                    onClicked: {
                        if (page.isFavourite)
                            removeFavouriteDialog.open()
                        else if (page.device.fingerprint !== undefined)
                            favouriteSheet.openFor(page.device)
                    }
                }
                ActionButton {
                    width: (actions.width - 12) / 2
                    icon: "verified-user"
                    label: i18n.t("deviceDetailsPage.verify") + i18n.rev
                    onClicked: verifyDialog.openFor(page.fingerprint)
                }
            }

            // ------------------------------------------------ Info
            Column {
                id: info
                x: ui.paddingLarge
                width: parent.width - 2 * ui.paddingLarge
                spacing: ui.paddingMedium

                Repeater {
                    model: [
                        { key: i18n.t("deviceDetailsPage.info.name") + i18n.rev, value: page.device.alias || "" },
                        { key: i18n.t("deviceDetailsPage.info.version") + i18n.rev,
                          value: page.device.version ? i18n.t("deviceDetailsPage.info.protocol",
                                                              { version: page.device.version }) : "" },
                        // LocalSend 1.19 dropped its "Address" row for channels.
                        { key: i18n.t("dialogs.addressInput.ip") + i18n.rev,
                          value: page.device.ip ? page.device.ip + ":" + page.device.port : "" }
                    ]

                    Column {
                        width: info.width

                        Label {
                            font.pixelSize: ui.fontSmall
                            color: ui.mutedColor
                            text: modelData.key
                        }
                        Label {
                            width: parent.width
                            textFormat: Text.PlainText
                            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                            text: modelData.value
                        }
                    }
                }
            }

            // ------------------------------------------------ Logs
            SettingsHeading { text: i18n.t("deviceDetailsPage.logs.title") + i18n.rev }

            // The log lines sit in a shaded box, like an internal log.
            Rectangle {
                x: ui.paddingLarge
                width: parent.width - 2 * ui.paddingLarge
                height: logColumn.height + 2 * 12
                radius: 8
                color: ui.cardColor

                Column {
                    id: logColumn
                    x: 12
                    y: 12
                    width: parent.width - 2 * 12
                    spacing: ui.paddingSmall

                    Label {
                        visible: logRepeater.count === 0
                        font.pixelSize: ui.fontSmall
                        color: ui.mutedColor
                        text: i18n.t("deviceDetailsPage.logs.empty") + i18n.rev
                    }

                    Repeater {
                        id: logRepeater
                        model: page.device.logs || []

                        Row {
                            width: logColumn.width
                            spacing: ui.paddingMedium

                            Label {
                                id: logTime
                                wrapMode: Text.NoWrap
                                font.pixelSize: ui.fontSmall
                                color: ui.mutedColor
                                text: "[" + modelData.time + "]"
                            }
                            Label {
                                width: parent.width - logTime.width - parent.spacing
                                font.pixelSize: ui.fontSmall
                                textFormat: Text.PlainText
                                text: modelData.text
                            }
                        }
                    }
                }
            }
        }
    }

    ScrollDecorator { flickableItem: flick }

    VerifyDialog { id: verifyDialog }

    FavoriteSheet { id: favouriteSheet }

    QueryDialog {
        id: removeFavouriteDialog
        titleText: i18n.t("dialogs.favoriteDeleteDialog.title") + i18n.rev
        message: Utils.autoText(i18n.t("dialogs.favoriteDeleteDialog.content",
                                       { name: page.device.alias || i18n.t("sendTab.thisDevice") })) + i18n.rev
        acceptButtonText: i18n.t("general.delete") + i18n.rev
        rejectButtonText: i18n.t("general.cancel") + i18n.rev
        onAccepted: favorites.remove(page.fingerprint)
    }
}
