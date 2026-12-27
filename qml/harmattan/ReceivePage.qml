// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common"

// Receive tab (home). Lives inside the TabGroup in main.qml.
Page {
    id: page

    // "Receive via link" was tapped (main.qml opens ReceiveLinkPage).
    signal linkRequested
    // The History button was tapped (main.qml opens HistoryPage).
    signal historyRequested

    // Everything above this y belongs to the logo + name block.
    property int contentBottom: linkButton.y

    Column {
        id: identity
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 24

        // Centered slightly above the middle of the page; pushed further up
        // only if it would run into the button below it.
        y: Math.max(0, Math.min(Math.round(page.height * 0.42 - height / 2),
                                page.contentBottom - 12 - height))

        Image {
            id: logo
            property int size: Math.max(48, Math.min(
                Math.round(page.width * 0.55),
                page.contentBottom - 36 - nameBlock.height - identity.spacing))

            anchors.horizontalCenter: parent.horizontalCenter
            width: size
            height: size
            sourceSize { width: size; height: size }
            fillMode: Image.PreserveAspectFit
            smooth: true
            source: "../common/images/localsend-logo.svg"

            // Slow clockwise spin, one turn per 15 s, like the official app.
            // Paused while the server is down, another tab is shown or the
            // app is in the background.
            NumberAnimation on rotation {
                from: 0
                to: 360
                duration: 15000
                loops: Animation.Infinite
                running: true
                paused: !(discovery.serverRunning && page.visible && Qt.application.active)
            }
        }

        Column {
            id: nameBlock
            anchors.horizontalCenter: parent.horizontalCenter

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                width: page.width - 2 * ui.paddingLarge
                horizontalAlignment: Text.AlignHCenter
                // Long names wrap between words, at most two lines, then "…".
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                maximumLineCount: 2
                elide: Text.ElideRight
                font.pixelSize: 48
                text: myDevice.alias
            }
            // Our hashtag, the last number of our IP, which others can type in
            // "Enter address"; "Offline" while the server is down.
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                font.pixelSize: ui.fontLarge
                text: discovery.serverRunning && network.localAddress !== ""
                      ? "#" + network.localAddress.split(".").pop()
                      : i18n.t("general.offline") + i18n.rev
            }
        }
    }

    Row {
        anchors { top: parent.top; right: parent.right; margins: ui.paddingMedium }

        IconButton {
            icon: "history"
            onClicked: page.historyRequested()
        }
        IconButton {
            icon: "info"
            onClicked: infoDialog.get().open()
        }
    }

    // Our own alias, address and port.
    LazyItem {
        id: infoDialog
        component: QueryDialog {
            titleText: i18n.t("receiveHistoryPage.entryActions.info") + i18n.rev
            message: i18n.rev + i18n.t("receiveTab.infoBox.alias") + " " + myDevice.alias
                     + "\n" + i18n.t("receiveTab.infoBox.ip") + " "
                     + (network.localAddress !== "" ? network.localAddress : "-")
                     + "\n" + i18n.t("receiveTab.infoBox.port") + " " + myDevice.port
            acceptButtonText: i18n.t("general.close") + i18n.rev
        }
    }

    // "Receive via link": browsers upload to us (ReceiveLinkPage).
    ActionButton {
        id: linkButton
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Math.max(24, Math.round(page.height * 0.08))
        }
        label: i18n.t("receiveTab.link") + i18n.rev
        onClicked: page.linkRequested()
    }
}
