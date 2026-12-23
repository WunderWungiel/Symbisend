// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Text entry for a text message, pushed by main.qml (Send tab > Text: new) or
// SelectionPage (tapping a text message: edit). The tick adds it to / updates
// it in `selection`, back discards.
Page {
    id: page

    // Index of the text item being edited in `selection`, -1 for a new one.
    property int editIndex: -1
    // Initial text, set when pushed.
    property string initialText: ""

    function confirm() {
        // Makes the keyboard hand over the word being typed.
        focusSink.forceActiveFocus()
        if (editIndex < 0)
            selection.addText(textArea.text) // empty text is ignored
        else
            selection.setText(editIndex, textArea.text) // empty text removes it
        page.pageStack.pop()
    }

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.pageStack.pop() }
    }

    Item { id: focusSink }

    PageHeader {
        id: header
        text: (page.editIndex < 0 ? i18n.t("dialogs.messageInput.title")
                                  : i18n.t("symbisend.send.editText")) + i18n.rev

        // Up here because the keyboard hides the toolbar.
        IconButton {
            onDark: true
            icon: "check"
            onClicked: page.confirm()
        }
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
            textFormat: TextEdit.PlainText
            text: page.initialText
            placeholderText: i18n.t("dialogs.messageInput.title") + i18n.rev
        }
    }
}
