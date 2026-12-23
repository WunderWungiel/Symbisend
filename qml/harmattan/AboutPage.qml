// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// About Symbisend. Opened from Settings > Other.
Page {
    id: page

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
    }

    Column {
        anchors {
            left: parent.left; right: parent.right
            verticalCenter: parent.verticalCenter
            margins: ui.paddingLarge
        }
        spacing: ui.paddingLarge

        Image {
            // Smaller in landscape, so everything fits without scrolling.
            property int size: Math.min(160, Math.round(page.height / 3))

            anchors.horizontalCenter: parent.horizontalCenter
            sourceSize { width: size; height: size }
            smooth: true
            source: "../common/images/symbisend.svg"
        }
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            font.pixelSize: ui.fontXLarge
            text: "Symbisend"
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: i18n.t("symbisend.about.descriptionHarmattan") + i18n.rev
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: i18n.t("aboutPage.author") + ": Wunder Wungiel" + i18n.rev
        }
    }
}
