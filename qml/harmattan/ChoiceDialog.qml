// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Picks one of `names`; chosen() gives its index. The platform's
// SelectionDialog only takes a ListModel, so one is filled whenever the names
// change. Not on opening: the platform then scrolls to the selected row before
// the list has its height, which leaves short lists scrolled out of view.
SelectionDialog {
    id: root

    property variant names: []

    signal chosen(int index)

    function fill() {
        list.clear()
        for (var i = 0; i < names.length; ++i)
            list.append({ name: names[i] })
    }

    function openAt(index) {
        selectedIndex = index
        open()
    }

    model: ListModel { id: list }
    onNamesChanged: fill()
    Component.onCompleted: fill()
    onAccepted: chosen(selectedIndex)
}
