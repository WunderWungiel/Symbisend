// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.symbian 1.1
import "../common"

// After a quick save, like the official app: offers to open the file that
// arrived last, and goes away by itself after 5 s. The buttons are our own
// because a CommonDialog rebuilds its buttons whenever their text changes,
// which would lose a tap during the countdown.
Dialog {
    id: root

    platformInverted: settings.theme == "light"

    property string filePath: ""
    property real buttonWidth: Math.floor((platformContentMaximumWidth - 4 * platformStyle.paddingSmall) / 3)

    function openFor(path) {
        filePath = path
        closeTimer.begin(5)
        open()
    }

    CountdownTimer {
        id: closeTimer
        onElapsed: root.close()
    }

    onStatusChanged: if (status == DialogStatus.Closing || status == DialogStatus.Closed) closeTimer.stop()

    // Sized from the column explicitly, like SendDialog.
    height: privateTitleHeight + contentColumn.height + privateButtonsHeight

    title: Item {
        anchors { left: parent.left; right: parent.right }
        height: platformStyle.graphicSizeSmall + 2 * platformStyle.paddingLarge

        Text {
            anchors { fill: parent; margins: platformStyle.paddingLarge }
            font { family: platformStyle.fontFamilyRegular; pixelSize: platformStyle.fontSizeLarge }
            color: root.platformInverted ? platformStyle.colorNormalLinkInverted
                                         : platformStyle.colorNormalLink
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            text: i18n.t("dialogs.openFile.title") + i18n.rev
        }
    }

    content: Column {
        id: contentColumn
        width: root.platformContentMaximumWidth

        Item { width: 1; height: platformStyle.paddingLarge }

        Label {
            platformInverted: root.platformInverted
            anchors { left: parent.left; right: parent.right; margins: platformStyle.paddingLarge }
            wrapMode: Text.Wrap
            text: i18n.t("dialogs.openFile.content") + i18n.rev
        }

        Item { width: 1; height: platformStyle.paddingLarge }
    }

    buttons: Item {
        width: parent.width
        height: privateStyle.toolBarHeightLandscape + 2 * platformStyle.paddingSmall

        Row {
            anchors.centerIn: parent
            spacing: platformStyle.paddingSmall

            ToolButton {
                width: root.buttonWidth
                height: privateStyle.toolBarHeightLandscape
                platformInverted: root.platformInverted
                text: i18n.t("general.open") + i18n.rev
                onClicked: {
                    root.close()
                    if (!history.openPath(root.filePath))
                        picker.showInfo(i18n.t("dialogs.cannotOpenFile.content",
                                                { file: root.filePath.substring(root.filePath.lastIndexOf("/") + 1) }))
                }
            }
            ToolButton {
                width: root.buttonWidth
                height: privateStyle.toolBarHeightLandscape
                platformInverted: root.platformInverted
                text: i18n.t("receiveHistoryPage.entryActions.showInFolder") + i18n.rev
                onClicked: {
                    root.close()
                    if (!history.openFolder(root.filePath.substring(0, root.filePath.lastIndexOf("/"))))
                        picker.showInfo(i18n.t("symbisend.openFile.cannotShowFolder"))
                }
            }
            ToolButton {
                width: root.buttonWidth
                height: privateStyle.toolBarHeightLandscape
                platformInverted: root.platformInverted
                text: i18n.t("general.close") + " (" + closeTimer.counter + ")" + i18n.rev
                onClicked: root.close()
            }
        }
    }
}
