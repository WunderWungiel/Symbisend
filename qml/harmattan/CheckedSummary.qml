// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// "Files: 3 · Size: 4 MB" below the header while anything is checked.
Item {
    id: root

    property int count: 0
    property string sizeText

    anchors { left: parent.left; right: parent.right }
    height: count > 0 ? label.height + 2 * ui.paddingMedium : 0

    Label {
        id: label
        anchors {
            left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
            leftMargin: ui.paddingLarge; rightMargin: ui.paddingLarge
        }
        visible: root.count > 0
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        font.pixelSize: ui.fontSmall
        color: ui.mutedColor
        text: i18n.t("sendTab.selection.files", { files: root.count }) + " · "
              + i18n.t("sendTab.selection.size", { size: root.sizeText }) + i18n.rev
    }
}
