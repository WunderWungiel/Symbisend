// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common"

// An incoming transfer (receiver): the offer with Decline / Accept, then the
// progress and the result. main.qml opens it when an offer arrives
// (receiver.state "request"), or at "receiving" / "failed" when an offer was
// accepted without asking (quick save, link auto accept). Options leaves for
// ReceiveOptionsPage and comes back.
BaseDialog {
    id: root

    signal optionsRequested
    signal verifyRequested(string fingerprint)

    property string recvState: receiver.state
    // A lone text message. Like the official app it stays on screen when the
    // sender withdraws it: it has arrived already.
    property bool showsMessage: receiver.isMessage
                                && (recvState == "request" || recvState == "finished"
                                    || recvState == "cancelled")
    property bool showsOffer: recvState == "request" || showsMessage

    // 75 -> "1:15"
    function formatTime(s) {
        var m = Math.floor(s / 60)
        var r = s % 60
        return m + ":" + (r < 10 ? "0" : "") + r
    }

    function offerText() {
        if (receiver.isMessage)
            return i18n.rev + (receiver.messageIsLink ? i18n.t("receivePage.subTitleLink")
                                                      : i18n.t("receivePage.subTitleMessage"))
        return i18n.rev + i18n.plural("receivePage.subTitle", receiver.fileCount)
                + " (" + selection.formatSize(receiver.totalSize) + ")"
    }

    function savedText() {
        return i18n.rev + i18n.plural("symbisend.receive.saved", receiver.filesDone,
                                      { name: receiver.peerAlias })
                + "\n" + i18n.t("symbisend.receive.savedTo", { folder: receiver.folders.join("\n") })
    }

    // A waiting message is answered as the dialog closes. Accepting does
    // nothing once the sender has withdrawn it.
    function dismiss() {
        if (recvState == "request")
            receiver.accept()
        hide()
    }

    titleText: {
        var rev = i18n.rev
        if (showsMessage) return i18n.t("symbisend.receive.message")
        if (recvState == "request") return i18n.t("receiveTab.title")
        if (recvState == "receiving")
            return i18n.t("progressPage.titleReceiving")
                    + (receiver.remainingSeconds < 0 ? ""
                       : " (" + formatTime(receiver.remainingSeconds) + ")")
        if (recvState == "finished") return i18n.t("general.finished")
        if (recvState == "finishedWithErrors") return i18n.t("progressPage.total.title.finishedError")
        if (recvState == "cancelled")
            return i18n.t(receiver.cancelledBy == "receiver" ? "progressPage.total.title.canceledReceiver"
                                                             : "progressPage.total.title.canceledSender")
        // Idle: declined, the dialog is on its way out.
        return root.recvState == "failed" ? i18n.t("general.error") : ""
    }

    onRecvStateChanged: {
        finishTimer.stop()
        // Declined (idle): nothing more to show. A finished quick save closes
        // at once, main.qml then offers to open the file.
        if (recvState == "idle" || receiver.quickSaved)
            hide()
        else if (recvState == "finished" && !receiver.isMessage && settings.autoFinish && wanted)
            finishTimer.begin(3)
    }
    // Closed by hand during the countdown.
    onWantedChanged: if (!wanted) finishTimer.stop()

    // settings.autoFinish, like the official app: once every file is saved the
    // Close button counts down "Close (3)", "Close (2)", ... and the dialog
    // closes by itself. Not for messages (they are there to be read) nor for
    // failed or cancelled transfers.
    CountdownTimer {
        id: finishTimer
        onElapsed: root.hide()
    }

    // ------------------------------------------------ Offer
    DialogLabel {
        visible: root.showsOffer
        font.pixelSize: ui.fontXLarge
        maximumLineCount: 2
        elide: Text.ElideRight
        text: receiver.peerAlias
    }

    // System name (LocalSend's deviceModel: "Windows", "Samsung", ...).
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        visible: root.showsOffer && receiver.peerDeviceModel != ""
        width: Math.min(systemText.paintedWidth + 24, parent.width)
        height: systemText.paintedHeight + 6
        radius: 4
        color: ui.dialogCardColor

        Text {
            id: systemText
            anchors.centerIn: parent
            textFormat: Text.PlainText
            font { family: "Nokia Pure Text"; pixelSize: ui.fontSmall }
            color: ui.dialogMutedColor
            text: receiver.peerDeviceModel
        }
    }

    DialogLabel {
        visible: root.showsOffer
        text: root.offerText()
    }

    // The message itself, scrollable if long.
    Rectangle {
        width: parent.width
        visible: root.showsMessage
        height: Math.min(messageText.paintedHeight, ui.landscape ? 90 : 260) + 2 * 12
        radius: 8
        color: ui.dialogCardColor

        Flickable {
            id: messageFlick
            anchors { fill: parent; margins: 12 }
            contentWidth: width
            contentHeight: messageText.paintedHeight
            flickableDirection: Flickable.VerticalFlick
            clip: true

            DialogLabel {
                id: messageText
                width: messageFlick.width
                horizontalAlignment: Text.AlignLeft
                text: receiver.message
            }
        }
    }

    Row {
        id: actions
        anchors.horizontalCenter: parent.horizontalCenter
        visible: root.showsOffer
        spacing: 12

        property real buttonWidth: root.showsMessage && receiver.messageIsLink ? root.thirdWidth : root.halfWidth

        // Like the official app: only for senders on https, whose fingerprint
        // is their certificate's hash (an anonymous sender, a browser on
        // "Receive via link", has none).
        ActionButton {
            onDark: true
            width: actions.buttonWidth
            icon: root.showsMessage ? "" : "verified-user"
            label: i18n.t("deviceDetailsPage.verify") + i18n.rev
            enabled: receiver.peerHttps && receiver.peerFingerprint !== ""
            onClicked: root.verifyRequested(receiver.peerFingerprint)
        }
        ActionButton {
            onDark: true
            visible: !root.showsMessage
            width: actions.buttonWidth
            icon: "edit"
            label: i18n.t("receiveOptionsPage.title") + i18n.rev
            onClicked: {
                root.hide()
                root.optionsRequested()
            }
        }
        ActionButton {
            onDark: true
            visible: root.showsMessage
            width: actions.buttonWidth
            label: i18n.t("general.copy") + i18n.rev
            onClicked: {
                picker.copyText(receiver.message)
                root.dismiss()
            }
        }
        ActionButton {
            onDark: true
            visible: root.showsMessage && receiver.messageIsLink
            width: actions.buttonWidth
            label: i18n.t("general.open") + i18n.rev
            onClicked: {
                Qt.openUrlExternally(receiver.message.replace(/^\s+|\s+$/g, ""))
                root.dismiss()
            }
        }
    }

    // ------------------------------------------------ Progress
    DialogLabel {
        visible: root.recvState == "receiving"
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        maximumLineCount: 4
        elide: Text.ElideRight
        text: i18n.rev + (receiver.fileName != "" ? receiver.fileName
                              : i18n.t("symbisend.receive.waitingFor", { name: receiver.peerAlias }))
              + (receiver.fileCount > 1
                 ? " (" + i18n.t("symbisend.general.xOfY",
                                 { curr: Math.min(receiver.filesDone + receiver.filesFailed + 1, receiver.fileCount),
                                   n: receiver.fileCount }) + ")"
                 : "")
    }

    ProgressBar {
        width: parent.width
        platformStyle: ProgressBarStyle { inverted: true }
        visible: root.recvState == "receiving" || root.recvState == "finishedWithErrors"
                 || (root.recvState == "finished" && !receiver.isMessage)
        minimumValue: 0
        maximumValue: 1
        value: receiver.progress
    }

    DialogLabel {
        visible: root.recvState == "receiving"
        font.pixelSize: ui.fontSmall
        color: ui.dialogMutedColor
        text: i18n.t("symbisend.general.xOfY", { curr: selection.formatSize(receiver.bytesReceived),
                                                 n: selection.formatSize(receiver.bytesTotal) }) + i18n.rev
    }

    // ------------------------------------------------ Result
    DialogLabel {
        visible: root.recvState == "failed" || root.recvState == "finishedWithErrors"
                 || (!receiver.isMessage && (root.recvState == "finished" || root.recvState == "cancelled"))
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        maximumLineCount: ui.landscape ? 6 : 14
        elide: Text.ElideRight
        text: {
            if (root.recvState == "finished")
                return root.savedText()
            if (root.recvState == "finishedWithErrors" && receiver.filesDone > 0)
                return root.savedText() + "\n" + receiver.errorText
            return receiver.errorText
        }
    }

    buttonItems: Row {
        spacing: 12

        ActionButton {
            onDark: true
            visible: root.recvState == "request" && !receiver.isMessage
            width: root.halfWidth
            icon: "close"
            label: i18n.t("general.decline") + i18n.rev
            onClicked: receiver.decline() // closes via state "idle"
        }
        ActionButton {
            onDark: true
            visible: root.recvState == "request" && !receiver.isMessage
            width: root.halfWidth
            icon: "check"
            label: i18n.t("general.accept") + i18n.rev
            enabled: receiveFiles.selectedCount > 0
            onClicked: receiver.accept()
        }
        ActionButton {
            onDark: true
            visible: (root.recvState != "request" && root.recvState != "idle") || receiver.isMessage
            label: i18n.rev + (root.recvState == "receiving" ? i18n.t("general.cancel")
                               : finishTimer.running ? i18n.t("general.close") + " (" + finishTimer.counter + ")"
                               : i18n.t("general.close"))
            onClicked: {
                if (root.recvState == "receiving")
                    receiver.cancel()
                else
                    root.dismiss()
            }
        }
    }
}
