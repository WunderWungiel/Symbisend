// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import "../common"

// After a quick save, like the official app: offers to open the file that
// arrived last, and goes away by itself after 5 s.
BaseDialog {
    id: root

    property string filePath: ""

    function openFor(path) {
        filePath = path
        closeTimer.begin(5)
        show()
    }

    titleText: i18n.t("dialogs.openFile.title") + i18n.rev
    closeOnTapOutside: true
    onWantedChanged: if (!wanted) closeTimer.stop()

    CountdownTimer {
        id: closeTimer
        onElapsed: root.hide()
    }

    DialogLabel { text: i18n.t("dialogs.openFile.content") + i18n.rev }

    buttonItems: [
        ActionButton {
            onDark: true
            label: i18n.t("general.open") + i18n.rev
            onClicked: {
                root.hide()
                if (!history.openPath(root.filePath))
                    picker.showInfo(i18n.t("dialogs.cannotOpenFile.content",
                                            { file: root.filePath.substring(root.filePath.lastIndexOf("/") + 1) }))
            }
        },
        ActionButton {
            onDark: true
            visible: history.canOpenFolder
            label: i18n.t("receiveHistoryPage.entryActions.showInFolder") + i18n.rev
            onClicked: {
                root.hide()
                if (!history.openFolder(root.filePath.substring(0, root.filePath.lastIndexOf("/"))))
                    picker.showInfo(i18n.t("symbisend.openFile.cannotShowFolder"))
            }
        },
        ActionButton {
            onDark: true
            label: i18n.t("general.close") + " (" + closeTimer.counter + ")" + i18n.rev
            onClicked: root.hide()
        }
    ]
}
