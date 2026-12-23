// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// On/off row. Tapping the row or the switch emits toggled(); the owner writes
// the setting, which flows back via `checked`:
//
//   SettingsSwitch {
//       title: "Quick save"
//       checked: settings.quickSave
//       onToggled: settings.quickSave = value
//   }
//
// The owner may refuse a change (not write the setting, e.g. to ask something
// first); the switch then flips back. With rowToggles: false, tapping the row
// only emits clicked(); the switch still toggles.
SettingsItem {
    id: root

    property bool checked: false
    property bool rowToggles: true
    signal toggled(bool value)

    onClicked: if (root.rowToggles) root.toggled(!root.checked)
    // The Switch flips its own `checked`, which breaks a plain binding; push
    // every change of the setting to it instead.
    onCheckedChanged: toggle.checked = root.checked

    Switch {
        id: toggle
        // It has no clicked signal, so a change that the setting doesn't have
        // yet is the user's.
        onCheckedChanged: {
            if (checked == root.checked)
                return
            root.toggled(checked)
            checked = root.checked // undo it if the owner refused
        }
        Component.onCompleted: checked = root.checked
    }
}
