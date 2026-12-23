// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// LocalSend's "Enter address": the IP of a device that wasn't found, either
// whole or, like the official app, as a hashtag: the last number of the IP,
// the rest being ours ("#79" = 192.168.1.79 while we are 192.168.1.x; the
// Receive tab shows our own). Confirm is greyed out until it is an address.
InputSheet {
    id: root

    signal addressEntered(string ip)

    // Hashtag or whole IP; hashtag first, like the official app.
    property bool hashtag: true
    // The first three numbers of our IP ("192.168.1"), "" while offline.
    // Like the official app, whatever the netmask.
    property string ipPrefix: network.localAddress.split(".").length == 4
                              ? network.localAddress.split(".").slice(0, 3).join(".") : ""
    property string address: parse(field.text, hashtag, ipPrefix)

    function openEmpty() {
        field.text = ""
        open()
    }

    function validNumber(text) {
        return /^[0-9]{1,3}$/.test(text) && parseInt(text, 10) <= 255
    }

    // The address typed in, "" if it isn't one.
    function parse(text, isHashtag, prefix) {
        text = text.replace(/^\s+|\s+$/g, "")
        if (isHashtag) {
            var number = text.replace(/^#\s*/, "")
            return prefix != "" && validNumber(number) ? prefix + "." + parseInt(number, 10) : ""
        }
        var parts = text.split(".")
        if (parts.length != 4)
            return ""
        for (var i = 0; i < 4; ++i) {
            if (!validNumber(parts[i]))
                return ""
        }
        return text
    }

    titleText: i18n.t("dialogs.addressInput.title") + i18n.rev
    valid: address != ""
    onAccepted: addressEntered(address)

    // Hashtag / IP Address, like the official ToggleButtons.
    ButtonRow {
        width: parent.width
        checkedButton: hashtagButton

        Button {
            id: hashtagButton
            text: i18n.t("dialogs.addressInput.hashtag") + i18n.rev
            onClicked: if (!root.hashtag) { root.hashtag = true; field.text = "" }
        }
        Button {
            text: i18n.t("dialogs.addressInput.ip") + i18n.rev
            onClicked: if (root.hashtag) { root.hashtag = false; field.text = "" }
        }
    }

    Item {
        width: parent.width
        height: field.height

        Label {
            id: fieldLabel
            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
            text: root.hashtag ? "#" : i18n.t("receiveTab.infoBox.ip") + i18n.rev
        }
        TextField {
            id: field
            anchors { left: fieldLabel.right; right: parent.right; leftMargin: 12 }
            maximumLength: root.hashtag ? 4 : 15
            inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
        }
    }

    // Like the official app: the example, and for a hashtag the address it
    // stands for.
    Label {
        width: parent.width
        color: ui.mutedColor
        font.pixelSize: ui.fontSmall
        text: i18n.rev + i18n.t("general.example") + ": "
              + (root.hashtag ? "123\n" + i18n.t("dialogs.addressInput.ip") + ": "
                                + (root.ipPrefix != "" ? root.ipPrefix : "192.168.1")
                                + "." + field.text.replace(/^#\s*/, "").replace(/^\s+|\s+$/g, "")
                              : (root.ipPrefix != "" ? root.ipPrefix : "192.168.1") + ".123")
    }
}
