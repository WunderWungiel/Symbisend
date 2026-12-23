// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// A full-page sheet for typing something in, with Cancel and Confirm at the
// top, where the keyboard can't cover them. Child items go into a scrolling
// column. Confirm is greyed out while `valid` is false.
Sheet {
    id: root

    property string titleText
    property bool valid: true
    default property alias contents: column.data

    acceptButtonText: i18n.t("general.confirm") + i18n.rev
    rejectButtonText: i18n.t("general.cancel") + i18n.rev

    function updateButton() {
        var button = getButton("acceptButton")
        if (button)
            button.enabled = valid
    }
    onValidChanged: updateButton()
    Component.onCompleted: updateButton()

    // Takes the focus from the text field, which closes the keyboard.
    onStatusChanged: if (status == DialogStatus.Closing) focusSink.forceActiveFocus()

    content: [
        // The platform's sheet is slightly see-through, and so is its header,
        // which our page headers would show through.
        Rectangle {
            y: -100 // more than the header has; the sheet clips it
            width: parent.width
            height: parent.height + 100
            color: ui.dark ? "black" : "#e0e1e2"
        },
        Flickable {
            id: flick
            anchors.fill: parent
            contentWidth: width
            contentHeight: column.height + 2 * ui.paddingLarge
            flickableDirection: Flickable.VerticalFlick

            Item { id: focusSink }

            Column {
                id: column
                x: ui.paddingLarge
                y: ui.paddingLarge
                width: flick.width - 2 * ui.paddingLarge
                spacing: 12

                Label {
                    width: parent.width
                    font.pixelSize: ui.fontXLarge
                    text: root.titleText
                }
            }
        }
    ]
}
