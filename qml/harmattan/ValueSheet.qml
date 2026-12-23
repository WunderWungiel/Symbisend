// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Asks for one line of text. The owner checks what was entered:
//
//   ValueSheet {
//       id: portSheet
//       titleText: "Port"
//       digitsOnly: true
//       onEntered: settings.port = parseInt(value, 10)
//   }
//   ...
//   onClicked: portSheet.openWith(settings.port)
InputSheet {
    id: root

    property bool digitsOnly: false
    property alias placeholderText: field.placeholderText

    signal entered(string value)

    function openWith(value) {
        field.text = String(value)
        open()
    }

    valid: field.text != "" || field.platformPreedit != ""
    onAccepted: entered(field.text)

    TextField {
        id: field
        width: parent.width
        maximumLength: 64
        inputMethodHints: root.digitsOnly ? Qt.ImhDigitsOnly
                                          : Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
    }
}
