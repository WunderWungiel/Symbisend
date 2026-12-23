// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1

// A square tile with the icon of one item (file, image, video or text).
Rectangle {
    id: root

    // The models' "kind" role: "file", "image", "video" or "text".
    property string kind

    width: ui.tileSize
    height: width
    radius: 8
    color: ui.badgeColor

    Image {
        anchors.centerIn: parent
        width: Math.round(parent.width * 0.55)
        height: width
        sourceSize { width: width; height: height }
        smooth: true
        source: ui.icon(root.kind == "image" ? "send-media"
                        : root.kind == "video" ? "send-video"
                        : root.kind == "text" ? "send-text" : "send-file")
    }
}
