// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// The official app's QR dialog: a QR code of `qrText`, with `address` below
// it, and `pin` below that if there is one.
BaseDialog {
    id: root

    property string address
    property string qrText
    property string pin

    titleText: i18n.t("dialogs.qr.title") + i18n.rev
    closeOnTapOutside: true

    // Black on white: some readers don't take a light code on dark.
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: ui.landscape ? 200 : 340
        height: width
        color: "white"

        Image {
            property int side: parent.width - 32
            anchors.centerIn: parent
            width: side
            height: side
            sourceSize { width: side; height: side }
            smooth: false
            source: root.qrText != "" ? "image://qrcode/000000/" + encodeURIComponent(root.qrText) : ""
        }
    }
    DialogLabel {
        wrapMode: Text.WrapAnywhere
        text: root.address
    }
    // Up to 64 characters, so it may have to wrap.
    DialogLabel {
        visible: root.pin != ""
        wrapMode: Text.WrapAnywhere
        text: "PIN: " + root.pin
    }

    buttonItems: ActionButton {
        onDark: true
        label: i18n.t("general.close") + i18n.rev
        onClicked: root.hide()
    }
}
