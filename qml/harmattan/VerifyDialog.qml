// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// LocalSend's Verify page as a dialog: the 16 icons or the text made from our
// fingerprint and the peer's (myDevice.verification()). Both devices show the
// same when they really talk to each other. Open with openFor(fingerprint).
BaseDialog {
    id: root

    // { text, icons } from myDevice.verification()
    property variant verification: ({ text: "", icons: [] })
    property bool showText: false
    property int iconSize: ui.landscape ? 40 : 64

    function openFor(fingerprint) {
        verification = myDevice.verification(fingerprint)
        showText = false
        modeRow.checkedButton = iconsButton
        show()
    }

    titleText: i18n.t("verifyPage.title") + i18n.rev
    closeOnTapOutside: true
    stackOrder: 1 // above ReceiveDialog

    // Icons / Text, like the official SegmentedButton.
    ButtonRow {
        id: modeRow
        anchors.horizontalCenter: parent.horizontalCenter
        // Its buttons don't get wider than this.
        width: Math.min(parent.width, 2 * 322)
        Button {
            id: iconsButton
            platformStyle: ButtonStyle { inverted: true }
            text: i18n.t("verifyPage.icons") + i18n.rev
            onClicked: root.showText = false
        }
        Button {
            platformStyle: ButtonStyle { inverted: true }
            text: i18n.t("verifyPage.text") + i18n.rev
            onClicked: root.showText = true
        }
    }

    Grid {
        anchors.horizontalCenter: parent.horizontalCenter
        visible: !root.showText
        columns: ui.landscape ? 8 : 4
        spacing: 20

        Repeater {
            model: root.verification.icons

            Image {
                width: root.iconSize
                height: root.iconSize
                sourceSize { width: root.iconSize; height: root.iconSize }
                source: "image://verify/" + modelData + "/ffffff"
            }
        }
    }

    DialogLabel {
        visible: root.showText
        wrapMode: Text.WrapAnywhere
        text: root.verification.text
    }

    DialogLabel {
        font.pixelSize: ui.fontSmall
        color: ui.dialogMutedColor
        text: i18n.t("verifyPage.question") + i18n.rev
    }

    buttonItems: ActionButton {
        onDark: true
        label: i18n.t("general.close") + i18n.rev
        onClicked: root.hide()
    }
}
