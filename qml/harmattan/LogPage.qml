// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Debug log (the last ~300 lines). Opened from Settings > Other.
Page {
    id: page

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
        ToolIcon { platformIconId: "toolbar-delete"; onClicked: logger.clear() }
    }

    PageHeader {
        id: header
        text: i18n.t("deviceDetailsPage.logs.title") + i18n.rev
    }

    // One delegate per line: new lines only lay out themselves, instead of
    // the whole log being one big re-wrapped text.
    ListView {
        id: list
        anchors {
            left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom
            leftMargin: ui.paddingMedium; rightMargin: ui.paddingMedium
        }
        // No rubber-banding past the first/last line.
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        model: logger.model

        // Follow the newest lines, unless the user scrolled up to read.
        property bool follow: true
        onMovementEnded: follow = atYEnd
        onCountChanged: if (follow) positionViewAtEnd()
        onHeightChanged: if (follow) positionViewAtEnd()

        delegate: Label {
            width: list.width
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
            font.pixelSize: 18
            text: model.line
        }
    }

    ScrollDecorator { flickableItem: list }
}
