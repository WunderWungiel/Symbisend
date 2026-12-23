// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common"

// Progress of a transfer started with sender.send() or sendToAddress():
// connecting, waiting for the receiver, total progress with the time left in
// the title, and the result. Cancel stops the transfer; Close just hides the
// finished one. A PIN is asked for on a sheet, which takes the dialog's place
// (a dialog and the keyboard don't fit in landscape). With settings.autoFinish
// a fully sent transfer closes by itself.
Item {
    id: root

    property bool active: false
    property string sendState: sender.state

    function open() {
        active = true
        update()
    }
    function close() {
        active = false
        update()
    }

    function update() {
        var askPin = active && sendState == "pin"
        if (active && !askPin)
            dialog.show()
        else
            dialog.hide()
        if (askPin)
            pinSheet.openEmpty()
        else if (pinSheet.status != DialogStatus.Closed)
            pinSheet.close()
    }

    // 75 -> "1:15"
    function formatTime(s) {
        var m = Math.floor(s / 60)
        var r = s % 60
        return m + ":" + (r < 10 ? "0" : "") + r
    }

    onSendStateChanged: {
        finishTimer.stop()
        update()
        if (sendState == "finished" && settings.autoFinish && active)
            finishTimer.begin(3)
    }

    CountdownTimer {
        id: finishTimer
        onElapsed: root.close()
    }

    InputSheet {
        id: pinSheet

        function openEmpty() {
            pinField.text = ""
            open()
        }

        titleText: i18n.t("dialogs.pin.title") + i18n.rev
        valid: pinField.text != "" || pinField.platformPreedit != ""
        onAccepted: sender.submitPin(pinField.text)
        onRejected: sender.cancel()

        Label {
            width: parent.width
            color: sender.errorText != "" ? ui.warningColor : ui.mutedColor
            text: sender.errorText != "" ? sender.errorText
                                         : i18n.t("symbisend.send.asksForPin", { name: sender.peerAlias }) + i18n.rev
        }
        TextField {
            id: pinField
            width: parent.width
            placeholderText: i18n.t("web.enterPin") + i18n.rev
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
        }
    }

    BaseDialog {
        id: dialog

        titleText: {
            var rev = i18n.rev
            var s = root.sendState
            if (s == "connecting") return i18n.t("symbisend.send.connecting")
            if (s == "hashing") return i18n.t("symbisend.send.preparing")
            if (s == "waiting") return i18n.t("sendPage.waiting")
            if (s == "pin") return i18n.t("dialogs.pin.title")
            if (s == "sending")
                return sender.remainingSeconds < 0 ? i18n.t("symbisend.send.totalProgress")
                                                   : i18n.t("progressPage.total.title.sending",
                                                            { time: root.formatTime(sender.remainingSeconds) })
            if (s == "finished") return i18n.t("general.finished")
            if (s == "finishedWithErrors") return i18n.t("progressPage.total.title.finishedError")
            if (s == "declined") return i18n.t("web.rejected")
            if (s == "cancelled")
                return i18n.t(sender.cancelledBy == "receiver" ? "progressPage.total.title.canceledReceiver"
                                                               : "progressPage.total.title.canceledSender")
            return i18n.t("general.error")
        }

        DialogLabel {
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            maximumLineCount: 8
            elide: Text.ElideRight
            text: {
                var rev = i18n.rev
                var peer = { name: sender.peerAlias }
                var s = root.sendState
                if (s == "connecting") return i18n.t("symbisend.send.connectingTo", peer)
                if (s == "hashing")
                    return i18n.t("sendPage.calculatingChecksum", { curr: sender.fileIndex, n: sender.fileCount })
                if (s == "waiting") return sender.peerAlias
                if (s == "sending")
                    return sender.fileName + (sender.fileCount > 1
                                              ? " (" + i18n.t("symbisend.general.xOfY",
                                                              { curr: sender.fileIndex, n: sender.fileCount }) + ")"
                                              : "")
                if (s == "finished") return i18n.t("symbisend.send.sentTo", peer)
                if (s == "finishedWithErrors")
                    return (sender.filesDone > 0
                            ? i18n.t("symbisend.send.sentSome", { curr: sender.filesDone, n: sender.fileCount,
                                                                 name: sender.peerAlias }) + "\n"
                            : "") + sender.errorText
                if (s == "cancelled")
                    return sender.errorText != "" ? sender.errorText : i18n.t("symbisend.general.transferCancelled")
                return sender.errorText
            }
        }

        ProgressBar {
            width: parent.width
            platformStyle: ProgressBarStyle { inverted: true }
            visible: root.sendState == "connecting" || root.sendState == "hashing"
                     || root.sendState == "waiting" || root.sendState == "sending"
                     || root.sendState == "finished" || root.sendState == "finishedWithErrors"
            indeterminate: root.sendState == "connecting" || root.sendState == "waiting"
            minimumValue: 0
            maximumValue: 1
            value: sender.progress
        }

        DialogLabel {
            visible: root.sendState == "sending"
            font.pixelSize: ui.fontSmall
            color: ui.dialogMutedColor
            text: i18n.t("symbisend.general.xOfY", { curr: selection.formatSize(sender.bytesSent),
                                                     n: selection.formatSize(sender.bytesTotal) }) + i18n.rev
        }

        buttonItems: ActionButton {
            onDark: true
            label: i18n.rev + (sender.busy ? i18n.t("general.cancel")
                               : finishTimer.running ? i18n.t("general.close") + " (" + finishTimer.counter + ")"
                               : i18n.t("general.close"))
            onClicked: {
                if (sender.busy) {
                    sender.cancel()
                } else {
                    finishTimer.stop()
                    root.close()
                }
            }
        }
    }
}
