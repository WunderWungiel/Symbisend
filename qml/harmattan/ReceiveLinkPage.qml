// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// "Receive via link" (like the official app's WebSharePage in receive mode):
// while this page is open, browsers that open the link get LocalSend's upload
// page and can send files to us. Leaving the page turns the link off.
// Incoming requests still open the ReceiveDialog (main.qml).
Page {
    id: page

    Component.onCompleted: webShare.startReceive()
    Component.onDestruction: webShare.stop()

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
    }

    PageHeader {
        id: header
        text: i18n.t("webReceivePage.title") + i18n.rev
    }

    Flickable {
        id: flick
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        contentWidth: width
        contentHeight: column.height
        flickableDirection: Flickable.VerticalFlick
        clip: true

        Column {
            id: column
            width: flick.width

            // The link, or why there is none.
            Item {
                width: column.width
                height: linkColumn.height + 2 * ui.paddingLarge

                Column {
                    id: linkColumn

                    property bool available: webShare.url != "" && discovery.serverRunning

                    x: ui.paddingLarge
                    y: ui.paddingLarge
                    width: parent.width - 2 * ui.paddingLarge
                    spacing: 12

                    Label {
                        width: parent.width
                        text: i18n.rev + (webShare.url == "" ? i18n.t("symbisend.receiveLink.noNetwork")
                              : !discovery.serverRunning ? i18n.t("symbisend.receiveLink.serverStopped")
                              : i18n.plural("webSharePage.openLink", 1))
                    }
                    Label {
                        visible: linkColumn.available
                        width: parent.width
                        wrapMode: Text.WrapAnywhere
                        font.pixelSize: ui.fontXLarge
                        text: webShare.url
                    }
                    Row {
                        visible: linkColumn.available
                        spacing: 12

                        ActionButton {
                            width: (linkColumn.width - 12) / 2
                            icon: "content-copy"
                            label: i18n.t("general.copy") + i18n.rev
                            onClicked: picker.copyText(webShare.url)
                        }
                        ActionButton {
                            width: (linkColumn.width - 12) / 2
                            icon: "qr-code"
                            label: i18n.t("dialogs.qr.title") + i18n.rev
                            onClicked: qrDialog.show()
                        }
                    }
                    ActionButton {
                        anchors.horizontalCenter: parent.horizontalCenter
                        visible: !linkColumn.available
                        label: (webShare.url == "" ? i18n.t("symbisend.receiveLink.connect")
                                                   : i18n.t("symbisend.receiveLink.startServer")) + i18n.rev
                        onClicked: {
                            if (webShare.url == "")
                                network.connectNetwork()
                            else
                                discovery.startServer()
                        }
                    }
                }
            }

            // Only for this link, off every time the page opens. Restarts
            // the server as https / http (the link changes with it).
            SettingsSwitch {
                title: i18n.t("webSharePage.encryption") + i18n.rev
                checked: webShare.encrypted
                onToggled: webShare.encrypted = value
            }
            SettingsNote {
                visible: webShare.encrypted
                text: i18n.t("webSharePage.encryptionHint") + i18n.rev
            }
            SettingsSwitch {
                title: i18n.t("webSharePage.autoAccept") + i18n.rev
                checked: settings.receiveViaLinkAutoAccept
                onToggled: settings.receiveViaLinkAutoAccept = value
            }
            // Only for this link (starts as the PIN from Settings). Turning it
            // on asks for the PIN; tapping the row while on changes it.
            SettingsSwitch {
                title: i18n.t("webSharePage.requirePin") + i18n.rev
                subTitle: webShare.pin != "" ? i18n.t("webSharePage.pinHint", { pin: webShare.pin }) + i18n.rev : ""
                checked: webShare.pin != ""
                rowToggles: false
                onClicked: pinSheet.openWith(webShare.pin)
                onToggled: {
                    if (value)
                        pinSheet.openWith("")
                    else
                        webShare.pin = ""
                }
            }
        }
    }

    ScrollDecorator { flickableItem: flick }

    // Like the official app, the code carries the PIN, so that a browser
    // opened from it doesn't ask; upload.html reads it from the query.
    QrCodeDialog {
        id: qrDialog
        address: webShare.url
        qrText: webShare.pin != "" ? webShare.url + "/?pin=" + encodeURIComponent(webShare.pin)
                                   : webShare.url
        pin: webShare.pin
    }

    ValueSheet {
        id: pinSheet
        titleText: i18n.t("dialogs.pin.title") + i18n.rev
        placeholderText: i18n.t("web.enterPin") + i18n.rev
        onEntered: webShare.pin = value
    }
}
