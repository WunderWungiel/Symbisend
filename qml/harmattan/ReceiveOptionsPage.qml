// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// LocalSend's receive options, opened from the offer in ReceiveDialog: where
// this transfer goes, and which files to take under what name. Everything
// lives in `receiver` and `receiveFiles`, so Accept in the dialog sees it.
// Leaves by itself when the offer ends (the sender withdrew it, the connection
// dropped); finished() tells main.qml to bring the dialog back.
Page {
    id: page

    signal finished

    function leave() {
        if (nameSheet.status != DialogStatus.Closed)
            nameSheet.close()
        page.pageStack.pop()
        finished()
    }

    // Also when the page arrives (or comes back from the folder browser): the
    // offer may have ended meanwhile.
    function checkOffer() {
        if (receiver.state != "request" && status == PageStatus.Active)
            leave()
    }

    onStatusChanged: checkOffer()

    Connections {
        target: receiver
        onStateChanged: page.checkOffer()
    }

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.leave() }
    }

    PageHeader {
        id: header
        text: i18n.t("receiveOptionsPage.title") + i18n.rev
    }

    // ------------------------------------------------ Folder, gallery, files
    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        // A pushed page has no size yet when it is created, and a ListView that
        // fills up then never makes room for its header.
        model: height > 0 ? receiveFiles : null

        header: Column {
            width: list.width

            SettingsItem {
                title: i18n.t("receiveOptionsPage.destination") + i18n.rev
                subTitle: receiver.folder
                onClicked: window.pickFolder(receiver.folder, function(path) { receiver.useFolder(path) })

                Image {
                    sourceSize { width: ui.iconSmall; height: ui.iconSmall }
                    source: ui.icon("edit")
                }
            }
            SettingsSwitch {
                title: i18n.t("receiveOptionsPage.saveToGallery") + i18n.rev
                checked: receiver.saveToGallery
                onToggled: receiver.saveToGallery = value
            }
            SettingsNote {
                visible: receiver.hasFolders && !receiver.saveToGallery
                text: i18n.t("receiveOptionsPage.saveToGalleryOff") + i18n.rev
            }
            Item {
                width: parent.width
                height: filesHeading.height

                SettingsHeading {
                    id: filesHeading
                    text: i18n.t("general.files") + i18n.rev
                }
                IconButton {
                    anchors { right: parent.right; rightMargin: ui.paddingMedium; bottom: parent.bottom }
                    icon: "undo"
                    onClicked: receiveFiles.reset()
                }
            }
        }

        delegate: Item {
            id: fileRow

            property bool isSelected: selected
            // The CheckBox flips its own `checked` when tapped, which breaks a
            // plain binding; push every change to it instead.
            onIsSelectedChanged: fileCheck.checked = isSelected

            width: list.width
            height: ui.rowHeight

            Image {
                id: fileIcon
                anchors { left: parent.left; leftMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
                sourceSize { width: 40; height: 40 }
                source: ui.icon(kind == "image" ? "send-media" : kind == "video" ? "send-video" : "send-file")
            }
            Column {
                anchors {
                    left: fileIcon.right; leftMargin: 12
                    right: editButton.left; rightMargin: ui.paddingSmall
                    verticalCenter: parent.verticalCenter
                }

                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    wrapMode: Text.NoWrap
                    elide: Text.ElideMiddle
                    text: name
                }
                Label {
                    width: parent.width
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                    font.pixelSize: ui.fontSmall
                    color: !selected ? ui.mutedColor : renamed ? ui.warningColor : ui.textColor
                    text: i18n.rev + (!selected ? i18n.t("general.skipped") : renamed ? i18n.t("general.renamed")
                                                         : i18n.t("general.unchanged")) + " - " + sizeText
                }
            }
            IconButton {
                id: editButton
                anchors { right: fileCheck.left; rightMargin: ui.paddingSmall; verticalCenter: parent.verticalCenter }
                icon: "edit"
                enabled: selected
                onClicked: nameSheet.openFor(index, originalName, editName)
            }
            CheckBox {
                id: fileCheck
                anchors { right: parent.right; rightMargin: ui.paddingLarge; verticalCenter: parent.verticalCenter }
                Component.onCompleted: checked = fileRow.isSelected
                onClicked: receiveFiles.setSelected(index, checked)
            }
        }
    }

    ScrollDecorator { flickableItem: list }

    FileNameSheet { id: nameSheet }
}
