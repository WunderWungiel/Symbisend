// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Our dialogs: a centred title, content in a column, and buttons below, all
// on the platform's black overlay (so light text in both themes).
//
// Use show() and hide() rather than open() and close(): the platform ignores
// close() while a dialog is still opening, and open() while it is closing,
// which happens here when a transfer changes state quickly. `wanted` is what
// the dialog ends up as.
Dialog {
    id: root

    property string titleText
    // Whether tapping beside the dialog closes it. Off by default: an offer
    // or a running transfer must not disappear by accident.
    property bool closeOnTapOutside: false
    property bool wanted: false
    // A dialog that opens on top of another one needs a higher value: by
    // itself the platform doesn't put the newest on top.
    property int stackOrder: 0
    Component.onCompleted: __fader().z = stackOrder

    // For two or three buttons side by side.
    property real halfWidth: Math.min(280, Math.floor((width - 12) / 2))
    property real thirdWidth: Math.min(240, Math.floor((width - 2 * 12) / 3))

    default property alias contents: contentColumn.data
    property alias buttonItems: buttonColumn.data

    signal dismissed

    function show() {
        wanted = true
        sync()
    }
    function hide() {
        wanted = false
        sync()
    }
    function sync() {
        if (wanted && status == DialogStatus.Closed)
            open()
        else if (!wanted && status == DialogStatus.Open)
            close()
    }

    // What the platform's Dialog calls when the overlay is tapped.
    function reject() {
        if (!closeOnTapOutside)
            return
        hide()
        dismissed()
    }

    platformStyle: DialogStyle { leftMargin: 24; rightMargin: 24 }

    // Not from the status change itself: that is still part of the animation.
    Timer {
        id: syncTimer
        interval: 1
        onTriggered: root.sync()
    }
    onStatusChanged: {
        if (status == DialogStatus.Open || status == DialogStatus.Closed)
            syncTimer.restart()
    }

    title: Item {
        width: root.width
        height: titleLabel.height + 20

        Label {
            id: titleLabel
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            font { pixelSize: ui.fontXLarge; bold: true }
            color: "white"
            maximumLineCount: 2
            elide: Text.ElideRight
            text: root.titleText
        }
    }

    content: Column {
        id: contentColumn
        width: root.width
        spacing: 12
    }

    buttons: Item {
        width: root.width
        height: buttonColumn.height + 28

        Column {
            id: buttonColumn
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
            spacing: 12
        }
    }
}
