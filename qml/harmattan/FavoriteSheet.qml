// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// LocalSend's favourite dialog: name, IP address and port of a device, saved
// to `favorites` on Confirm. Open with openFor(device), device being a
// peerModel.peer() map, openEdit(favorites.favorite(...)) for an existing one,
// or openNew() to type in an address: Confirm then asks the device who it is
// first (lookingUp), since a favourite is kept by its fingerprint. An empty
// name = "(auto)": the device's own alias.
InputSheet {
    id: root

    property string fingerprint
    // The device's own alias, "" if unknown (editing a custom-named
    // favourite of a device that isn't discovered right now).
    property string deviceAlias
    property bool editing: false
    // openNew(): the lookup in flight after Confirm, and its address.
    property string lookUpIp
    property real lookUpId: 0
    property bool lookingUp: lookUpId != 0

    property string ip: ipField.text.replace(/^\s+|\s+$/g, "")
    property int port: /^[0-9]+$/.test(portField.text) ? parseInt(portField.text, 10) : 0

    titleText: (editing ? i18n.t("dialogs.favoriteEditDialog.titleEdit")
                        : i18n.t("dialogs.favoriteEditDialog.titleAdd")) + i18n.rev
    valid: validIp(ip) && port >= 1 && port <= 65535

    function clearLookUp() {
        lookUpId = 0
        lookUpIp = ""
    }

    function openFor(device) {
        editing = false
        clearLookUp()
        fingerprint = device.fingerprint || ""
        deviceAlias = device.alias || ""
        nameField.text = deviceAlias
        ipField.text = device.ip || ""
        portField.text = device.port ? String(device.port) : ""
        open()
    }

    function openNew() {
        editing = false
        clearLookUp()
        fingerprint = ""
        deviceAlias = ""
        nameField.text = ""
        ipField.text = ""
        portField.text = String(settings.port)
        open()
    }

    function openEdit(favourite) {
        editing = true
        clearLookUp()
        fingerprint = favourite.fingerprint || ""
        var peer = peerModel.peer(fingerprint)
        deviceAlias = favourite.customAlias ? (peer.alias || "") : (favourite.alias || "")
        nameField.text = favourite.alias || ""
        ipField.text = favourite.ip || ""
        portField.text = favourite.port ? String(favourite.port) : ""
        open()
    }

    // Same check as FavoritesModel::add().
    function validIp(text) {
        var parts = text.split(".")
        if (parts.length != 4)
            return false
        for (var i = 0; i < 4; ++i) {
            if (!/^[0-9]{1,3}$/.test(parts[i]) || parseInt(parts[i], 10) > 255)
                return false
        }
        return true
    }

    function save(fp, address) {
        if (!favorites.add(fp, nameField.text, deviceAlias, address, port))
            picker.showInfo(editing ? i18n.t("symbisend.favorites.saveFailed") : i18n.t("symbisend.favorites.addFailed"))
    }

    function lookUpFinished(fp, error) {
        var address = lookUpIp
        clearLookUp()
        if (error != "") {
            picker.showInfo(error)
            reopenTimer.start()
            return
        }
        deviceAlias = peerModel.peer(fp).alias || ""
        save(fp, address)
    }

    onAccepted: {
        if (fingerprint != "") {
            save(fingerprint, ip)
        } else {
            lookUpIp = ip
            lookUpId = discovery.lookUp(ip, port)
        }
    }
    onRejected: clearLookUp()

    Connections {
        target: discovery
        onLookUpFinished: {
            // Ignore results of a cancelled or unrelated lookup, even at the
            // same address.
            if (lookupId != 0 && lookupId == root.lookUpId)
                root.lookUpFinished(fingerprint, error)
        }
    }

    // Nobody there: the sheet comes back with what was typed, once it has
    // finished closing.
    Timer {
        id: reopenTimer
        interval: 100
        repeat: true
        onTriggered: {
            if (root.status == DialogStatus.Closed) {
                stop()
                root.open()
            }
        }
    }

    Label {
        color: ui.mutedColor
        text: i18n.t("dialogs.favoriteEditDialog.name") + i18n.rev
    }
    TextField {
        id: nameField
        width: parent.width
        maximumLength: 64
        placeholderText: i18n.t("dialogs.favoriteEditDialog.auto") + i18n.rev
        inputMethodHints: Qt.ImhNoPredictiveText
    }
    Label {
        color: ui.mutedColor
        text: i18n.t("dialogs.favoriteEditDialog.ip") + i18n.rev
    }
    TextField {
        id: ipField
        width: parent.width
        maximumLength: 15
        inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
    }
    Label {
        color: ui.mutedColor
        text: i18n.t("dialogs.favoriteEditDialog.port") + i18n.rev
    }
    TextField {
        id: portField
        width: parent.width
        maximumLength: 5
        inputMethodHints: Qt.ImhDigitsOnly
    }
}
