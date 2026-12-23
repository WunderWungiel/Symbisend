// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// A received text message, in full, pushed by HistoryPage. The text can be
// selected; the toolbar button copies all of it.
Page {
    id: page

    // Set when pushed.
    property string senderAlias: ""
    property string text: ""

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
        ToolIcon {
            iconSource: ui.icon("content-copy")
            onClicked: picker.copyText(page.text)
        }
    }

    PageHeader {
        id: header
        text: page.senderAlias
    }

    Flickable {
        id: flick
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        contentWidth: width
        contentHeight: textArea.height + 2 * ui.paddingLarge
        flickableDirection: Flickable.VerticalFlick
        clip: true

        TextArea {
            id: textArea
            x: ui.paddingLarge
            y: ui.paddingLarge
            width: flick.width - 2 * ui.paddingLarge
            height: Math.max(implicitHeight, flick.height - 2 * ui.paddingLarge)
            readOnly: true
            textFormat: TextEdit.PlainText
            text: page.text
        }
    }

    ScrollDecorator { flickableItem: flick }
}
