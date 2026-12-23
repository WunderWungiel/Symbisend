// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// One discovered device on the Send page: its type's icon, the name with
// protocol and system badges below it, and an info button.
RowItem {
    id: root

    property string name
    property string deviceType    // LocalSend: mobile, desktop, web, headless, server
    property string protocol      // "http" / "https"
    property string system        // LocalSend deviceModel: "Linux", "Samsung", ...
    property bool favorite: false // shows a check mark after the name

    signal infoClicked

    height: Math.max(88, texts.height + 24)

    // LocalSend treats a missing/unknown device type as a desktop.
    function iconName(type) {
        if (type == "mobile" || type == "web" || type == "headless" || type == "server")
            return type
        return "desktop"
    }

    Image {
        id: typeIcon
        anchors { left: parent.left; leftMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
        width: ui.iconMedium
        height: ui.iconMedium
        sourceSize { width: ui.iconMedium; height: ui.iconMedium }
        source: ui.icon("device-" + root.iconName(root.deviceType))
    }

    Column {
        id: texts
        anchors {
            left: typeIcon.right; leftMargin: ui.paddingLarge
            right: infoButton.left; rightMargin: ui.paddingMedium
            verticalCenter: parent.verticalCenter
        }
        spacing: ui.paddingSmall

        Item {
            width: parent.width
            height: nameText.height

            // Measures the whole name: nameText's own size is the elided one.
            Label {
                id: nameMeasure
                visible: false
                wrapMode: Text.NoWrap
                font: nameText.font
                text: root.name
            }
            Label {
                id: nameText
                // As wide as the name, so that the mark comes right after it.
                width: Math.min(Math.ceil(nameMeasure.paintedWidth) + 1,
                                parent.width - (root.favorite ? favoriteMark.width + ui.paddingMedium : 0))
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                font.bold: true
                text: root.name
            }
            Image {
                id: favoriteMark
                anchors {
                    left: nameText.right; leftMargin: ui.paddingMedium
                    verticalCenter: nameText.verticalCenter
                }
                visible: root.favorite
                width: 24
                height: 24
                sourceSize { width: 24; height: 24 }
                source: ui.icon("check-circle")
            }
        }

        Row {
            spacing: ui.paddingMedium

            Repeater {
                model: [root.protocol.toUpperCase(), root.system]

                Rectangle {
                    visible: modelData != ""
                    width: badgeText.paintedWidth + 16
                    height: badgeText.paintedHeight + 4
                    radius: 4
                    color: ui.badgeColor

                    Label {
                        id: badgeText
                        anchors.centerIn: parent
                        wrapMode: Text.NoWrap
                        font.pixelSize: 18
                        color: ui.mutedColor
                        text: modelData
                    }
                }
            }
        }
    }

    IconButton {
        id: infoButton
        anchors { right: parent.right; rightMargin: ui.paddingMedium; verticalCenter: parent.verticalCenter }
        icon: "info"
        onClicked: root.infoClicked()
    }
}
