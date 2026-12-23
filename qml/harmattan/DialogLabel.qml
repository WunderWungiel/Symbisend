// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Text in a BaseDialog: centred, and light in both themes.
Label {
    width: parent ? parent.width : 0
    horizontalAlignment: Text.AlignHCenter
    wrapMode: Text.Wrap
    color: "white"
    // Names and messages come from other devices.
    textFormat: Text.PlainText
}
