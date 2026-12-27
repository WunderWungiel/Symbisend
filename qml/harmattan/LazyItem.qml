// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1

// A dialog, sheet or page that is only created when it is first needed, as
// the phone takes long to create them all at startup:
//
//   LazyItem { id: themeDialog; component: ChoiceDialog { ... } }
//   ...
//   onClicked: themeDialog.get().openAt(0)
//
// Give a file as `source` instead to not even compile it before.
Item {
    id: root

    property Component component
    property url source
    // What the item becomes a child of.
    property Item container: parent
    // null until get() is called.
    property Item item: null

    function get() {
        if (!item) {
            var maker = component ? component : Qt.createComponent(source)
            if (maker.status == Component.Error)
                console.log("LazyItem:", maker.errorString())
            else
                item = maker.createObject(container)
        }
        return item
    }
}
