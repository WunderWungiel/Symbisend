// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.symbian 1.1

// LocalSend's "Enter address": the IP of a device that wasn't found, either
// whole or, like the official app, as a hashtag: the last number of the IP,
// the rest being ours ("#79" = 192.168.1.79 while we are 192.168.1.x; the
// Receive tab shows our own). addressEntered() comes once the dialog is gone,
// for a valid address only; the text stays for the next time, e.g. to correct
// a typo.
CommonDialog {
    id: root

    signal addressEntered(string ip)

    // What Confirm left for afterClose; "" = it was invalid.
    property string enteredIp
    // Hashtag or whole IP; hashtag first, like the official app.
    property bool hashtag: true
    // The first three numbers of our IP ("192.168.1"), "" while offline.
    // Like the official app, whatever the netmask.
    property string ipPrefix: network.localAddress.split(".").length == 4
                              ? network.localAddress.split(".").slice(0, 3).join(".") : ""

    platformInverted: settings.theme == "light"
    titleText: i18n.t("dialogs.addressInput.title") + i18n.rev
    buttonTexts: [i18n.t("general.cancel") + i18n.rev, i18n.t("general.confirm") + i18n.rev]

    function validNumber(text) {
        return /^[0-9]{1,3}$/.test(text) && parseInt(text, 10) <= 255
    }

    // The address typed in, "" if it isn't one.
    function address(text) {
        if (!hashtag)
            return validIp(text) ? text : ""
        var number = text.replace(/^#\s*/, "")
        return ipPrefix != "" && validNumber(number) ? ipPrefix + "." + parseInt(number, 10) : ""
    }

    function validIp(text) {
        var parts = text.split(".")
        if (parts.length != 4)
            return false
        for (var i = 0; i < 4; ++i) {
            if (!validNumber(parts[i]))
                return false
        }
        return true
    }

    // The dialog closes on every button; after a mistake it opens again with
    // what was typed, and the next dialog must not open while this one closes.
    Timer {
        id: afterClose
        interval: 300
        onTriggered: {
            if (root.enteredIp != "")
                root.addressEntered(root.enteredIp)
            else
                root.open()
        }
    }

    content: Item {
        width: root.platformContentMaximumWidth
        height: fields.height + 2 * platformStyle.paddingLarge

        Column {
            id: fields
            anchors {
                left: parent.left; right: parent.right
                verticalCenter: parent.verticalCenter
                margins: platformStyle.paddingLarge
            }
            spacing: platformStyle.paddingSmall

            // Hashtag / IP Address, like the official ToggleButtons.
            // ButtonRow checks the clicked button itself (exclusive).
            ButtonRow {
                width: parent.width
                checkedButton: root.hashtag ? hashtagButton : ipButton
                Button {
                    id: hashtagButton
                    platformInverted: root.platformInverted
                    text: i18n.t("dialogs.addressInput.hashtag") + i18n.rev
                    onClicked: if (!root.hashtag) { root.hashtag = true; ipField.text = "" }
                }
                Button {
                    id: ipButton
                    platformInverted: root.platformInverted
                    text: i18n.t("dialogs.addressInput.ip") + i18n.rev
                    onClicked: if (root.hashtag) { root.hashtag = false; ipField.text = "" }
                }
            }

            Item {
                width: parent.width
                height: ipField.height

                Label {
                    id: ipLabel
                    platformInverted: root.platformInverted
                    anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                    text: root.hashtag ? "#" : i18n.t("receiveTab.infoBox.ip") + i18n.rev
                }
                TextField {
                    id: ipField
                    platformInverted: root.platformInverted
                    anchors {
                        left: ipLabel.right; right: parent.right
                        leftMargin: platformStyle.paddingMedium
                    }
                    maximumLength: root.hashtag ? 4 : 15
                    inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
                }
            }

            Label {
                platformInverted: root.platformInverted
                color: platformInverted ? platformStyle.colorNormalMidInverted
                                        : platformStyle.colorNormalMid
                font.pixelSize: platformStyle.fontSizeSmall
                // Like the official app: the example, and for a hashtag the
                // address it stands for.
                text: i18n.rev + i18n.t("general.example") + ": "
                      + (root.hashtag ? "123\n" + i18n.t("dialogs.addressInput.ip") + ": "
                                        + (root.ipPrefix != "" ? root.ipPrefix : "192.168.1")
                                        + "." + ipField.text.replace(/^#\s*/, "").replace(/^\s+|\s+$/g, "")
                                      : (root.ipPrefix != "" ? root.ipPrefix : "192.168.1") + ".123")
            }
        }
    }

    onButtonClicked: {
        ipField.closeSoftwareInputPanel()
        if (index != 1)
            return
        enteredIp = address(ipField.text.replace(/^\s+|\s+$/g, ""))
        if (enteredIp == "")
            picker.showInfo(i18n.t("symbisend.general.invalidIp"))
        afterClose.start()
    }
}
