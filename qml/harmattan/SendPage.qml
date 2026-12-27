// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common"

// Send tab: what to send, and the nearby LocalSend devices.
Page {
    id: page

    // main.qml opens the pages for these.
    signal deviceInfoRequested(string fingerprint)
    signal editSelectionRequested()
    // main.qml calls sendToFavorite() when a favourite is tapped there.
    signal favoritesRequested()
    signal fileBrowserRequested()
    signal galleryRequested()
    signal textRequested()
    signal folderRequested()

    // The Selection card's Add button toggles the send option row below it.
    property bool addOptionsShown: false

    function paste() {
        var text = picker.clipboardText()
        if (text.length > 0)
            selection.addText(text)
        else
            picker.checkClipboard() // emptied meanwhile: just disable the button
    }

    // A copy made in another app may not be signalled, so look at the
    // clipboard again whenever the Paste button may come into view.
    function updateClipboard() {
        if (page.visible && Qt.application.active)
            picker.checkClipboard()
    }
    onVisibleChanged: updateClipboard()
    Connections {
        target: Qt.application
        onActiveChanged: page.updateClipboard()
    }

    // The Send tab is the selected one (it may be under a pushed page).
    property bool currentTab: false
    onCurrentTabChanged: discoverIfEmpty()

    // Like the official app, look for devices when the tab opens and there
    // are none; the list is otherwise only touched by the refresh button.
    function discoverIfEmpty() {
        // No scans while sending or receiving: they would compete with the transfer.
        if (page.currentTab && Qt.application.active && peerModel.count === 0
                && !sender.busy && !receiver.busy)
            discovery.discover()
    }
    Connections {
        target: network
        onOnlineChanged: page.discoverIfEmpty()
    }

    // There must be something to send before a device is chosen.
    function checkSelection() {
        if (selection.count > 0)
            return true
        picker.showInfo(i18n.t("dialogs.noFiles.content"))
        return false
    }

    // After sender.send(), sendToAddress() or sendToFavorite().
    function showSendResult(started) {
        if (started)
            sendDialog.get().open()
        else if (sender.errorText != "")
            picker.showInfo(sender.errorText)
    }

    function sendTo(fingerprint) {
        if (checkSelection())
            showSendResult(sender.send(fingerprint))
    }

    function sendToFavorite(fingerprint) {
        if (checkSelection())
            showSendResult(sender.sendToFavorite(fingerprint))
    }

    Connections {
        target: selection
        onFolderTruncated: picker.showInfo(i18n.t("symbisend.send.folderTruncated", { n: maxFiles }))
        // Start collapsed again the next time the card appears.
        onCountChanged: if (selection.count === 0) page.addOptionsShown = false
    }

    PageHeader {
        id: header
        text: i18n.t("sendTab.nearbyDevices") + i18n.rev

        IconButton {
            onDark: true
            themeIcon: "toolbar-refresh"
            enabled: !discovery.scanning
            onClicked: discovery.refresh()
        }
        IconButton {
            onDark: true
            icon: "ads-click"
            onClicked: if (page.checkSelection()) addressSheet.get().openEmpty()
        }
        IconButton {
            onDark: true
            icon: "favorite"
            onClicked: page.favoritesRequested()
        }
    }

    // Scrolls as a whole: in landscape the card leaves little room for the
    // devices below it.
    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        // A ListView that fills up before it has a size makes no room for its
        // header.
        model: height > 0 ? peerModel : null

        header: Item {
            width: list.width
            height: options.height + 2 * 12

            Column {
                id: options
                x: ui.paddingLarge
                y: 12
                width: parent.width - 2 * ui.paddingLarge
                spacing: 12

                SelectionCard {
                    width: parent.width
                    visible: selection.count > 0
                    onEditClicked: page.editSelectionRequested()
                    onAddClicked: page.addOptionsShown = !page.addOptionsShown
                }

                // Once there is something to send, this row only comes back
                // below the card while its Add button is toggled on.
                Row {
                    id: sendOptions
                    width: parent.width
                    spacing: 6
                    visible: selection.count === 0 || page.addOptionsShown
                    onVisibleChanged: page.updateClipboard()

                    property real buttonWidth: (width - 4 * spacing) / 5

                    SendOptionButton {
                        width: sendOptions.buttonWidth
                        label: i18n.t("sendTab.picker.file") + i18n.rev
                        icon: "send-file"
                        onClicked: page.fileBrowserRequested()
                    }
                    SendOptionButton {
                        width: sendOptions.buttonWidth
                        label: i18n.t("sendTab.picker.media") + i18n.rev
                        icon: "send-media"
                        onClicked: page.galleryRequested()
                    }
                    SendOptionButton {
                        width: sendOptions.buttonWidth
                        label: i18n.t("sendTab.picker.clipboard") + i18n.rev
                        icon: "send-paste"
                        enabled: picker.clipboardHasText
                        onClicked: page.paste()
                    }
                    SendOptionButton {
                        width: sendOptions.buttonWidth
                        label: i18n.t("sendTab.picker.text") + i18n.rev
                        icon: "send-text"
                        onClicked: page.textRequested()
                    }
                    SendOptionButton {
                        width: sendOptions.buttonWidth
                        label: i18n.t("sendTab.picker.folder") + i18n.rev
                        icon: "send-folder"
                        onClicked: page.folderRequested()
                    }
                }
            }
        }

        delegate: PeerItem {
            width: list.width
            name: model.displayName
            favorite: model.favorite
            deviceType: model.deviceType
            protocol: model.protocol
            system: model.deviceModel
            onInfoClicked: page.deviceInfoRequested(model.fingerprint)
            onClicked: page.sendTo(model.fingerprint)
        }

        footer: Item {
            width: list.width
            height: peerModel.count === 0 ? 96 : 0
            visible: peerModel.count === 0

            Row {
                anchors.centerIn: parent
                spacing: 12

                BusyIndicator {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: discovery.scanning
                    running: visible
                }
                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    color: ui.mutedColor
                    text: (discovery.scanning ? i18n.t("symbisend.send.searching")
                                              : i18n.t("symbisend.send.noDevices")) + i18n.rev
                }
            }
        }
    }

    ScrollDecorator { flickableItem: list }

    LazyItem { id: sendDialog; component: SendDialog {} }

    LazyItem {
        id: addressSheet
        component: AddressSheet {
            onAddressEntered: page.showSendResult(sender.sendToAddress(ip))
        }
    }
}
