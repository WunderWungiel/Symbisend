// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// The Send page's Media button: the phone's photos and videos (`gallery`),
// newest first; tap to check any number, then Add puts them into the
// selection.
Page {
    id: page

    // Scanned again each time the page is opened (new photos); closing it
    // stops the scan and the thumbnails not yet started.
    onStatusChanged: {
        if (status == PageStatus.Activating)
            gallery.load()
        else if (status == PageStatus.Deactivating)
            gallery.close()
    }

    tools: ToolBarLayout {
        ToolIcon {
            platformIconId: "toolbar-back"
            onClicked: {
                gallery.clearChecked()
                page.pageStack.pop()
            }
        }
        ToolButton {
            enabled: gallery.checkedCount > 0
            text: (gallery.checkedCount > 0
                   ? i18n.t("general.add") + " (" + gallery.checkedCount + ")"
                   : i18n.t("general.add")) + i18n.rev
            onClicked: {
                selection.addFiles(gallery.checkedFiles())
                gallery.clearChecked()
                page.pageStack.pop()
            }
        }
    }

    PageHeader {
        id: header
        text: i18n.t("sendTab.picker.media") + i18n.rev
    }

    CheckedSummary {
        id: summary
        anchors.top: header.bottom
        count: gallery.checkedCount
        sizeText: gallery.checkedSizeText
    }

    GridView {
        id: grid
        anchors { left: parent.left; right: parent.right; top: summary.bottom; bottom: parent.bottom }
        clip: true
        model: gallery
        // The rows just below the screen start loading early.
        cacheBuffer: cellHeight * 2

        // 3 across in portrait, 5 in landscape, so the tiles stay about the
        // same size.
        cellWidth: Math.floor(width / (page.width > page.height ? 5 : 3))
        cellHeight: cellWidth

        delegate: Item {
            id: cell

            property bool failed: model.thumbFailed || thumb.status == Image.Error

            width: grid.cellWidth
            height: grid.cellHeight

            Rectangle {
                id: tile
                anchors { fill: parent; margins: 1 }
                color: ui.dark ? "#262626" : "#d8d8d8"
                clip: true

                // The cached thumbnail, not the photo itself; "" until the
                // worker has made it.
                Image {
                    id: thumb
                    anchors.fill: parent
                    asynchronous: true
                    smooth: true
                    fillMode: Image.PreserveAspectCrop
                    source: model.thumb
                }

                // Delegates exist only for cells in or near view, so this asks
                // for exactly the thumbnails that are needed. 4/3 of the tile,
                // so a 4:3 photo still covers it when cropped.
                Component.onCompleted: {
                    if (model.thumb == "" && !model.thumbFailed)
                        gallery.requestThumb(index, Math.round(grid.cellWidth * 4 / 3))
                }

                BusyIndicator {
                    anchors.centerIn: parent
                    running: (model.thumb == "" && !model.thumbFailed) || thumb.status == Image.Loading
                    visible: running
                }

                // A photo the phone cannot decode.
                Label {
                    anchors.centerIn: parent
                    visible: !model.isVideo && cell.failed
                    color: ui.mutedColor
                    text: "?"
                }

                // A video without a thumbnail: icon and file name instead.
                Image {
                    anchors.centerIn: parent
                    visible: model.isVideo && cell.failed
                    sourceSize { width: 64; height: 64 }
                    source: ui.icon("send-video")
                }
                Label {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 4 }
                    visible: model.isVideo && cell.failed
                    textFormat: Text.PlainText
                    wrapMode: Text.NoWrap
                    elide: Text.ElideMiddle
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: 16
                    color: ui.mutedColor
                    text: model.name
                }

                // A video with its thumbnail: a play button in the middle, so
                // it isn't taken for a photo.
                Rectangle {
                    id: playCircle
                    anchors.centerIn: parent
                    visible: model.isVideo && thumb.status == Image.Ready
                    width: 64
                    height: 64
                    radius: 32
                    smooth: true
                    color: "#99000000"

                    Image {
                        anchors.centerIn: parent
                        sourceSize { width: 44; height: 44 }
                        source: "../common/images/play-arrow.svg"
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    visible: model.checked
                    color: "#73000000"

                    Image {
                        anchors { top: parent.top; right: parent.right; margins: 6 }
                        sourceSize { width: 40; height: 40 }
                        source: "../common/images/check-circle.svg"
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: gallery.toggle(index)
            }
        }
    }

    ScrollDecorator { flickableItem: grid }

    Column {
        anchors.centerIn: grid
        spacing: 12
        visible: gallery.loading && grid.count === 0

        BusyIndicator {
            anchors.horizontalCenter: parent.horizontalCenter
            running: parent.visible
            platformStyle: BusyIndicatorStyle { size: "large" }
        }
        // How many found so far, as the scan can take a while.
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            color: ui.mutedColor
            text: gallery.found
        }
    }

    Label {
        anchors.centerIn: grid
        visible: !gallery.loading && grid.count === 0
        color: ui.mutedColor
        text: i18n.t("assetPicker.emptyList") + i18n.rev
    }
}
