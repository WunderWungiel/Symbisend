// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// The Send page's File button: browse MyDocs and check any number of files,
// then Add puts them into the selection (whole folders come from the Folder
// button). The check marks live in C++ (`fileBrowser`) and stay while moving
// between folders. Back goes one folder up, or closes the page at the top.
Page {
    id: page

    // Each time the page is opened it starts at the top again.
    onStatusChanged: {
        if (status == PageStatus.Activating)
            fileBrowser.openStart()
    }

    function back() {
        if (fileBrowser.atRoot) {
            fileBrowser.clearChecked()
            page.pageStack.pop()
            return
        }
        var from = fileBrowser.up()
        if (from >= 0)
            list.positionViewAtIndex(from, ListView.Center)
    }

    function addChecked() {
        selection.addFiles(fileBrowser.checkedFiles())
        fileBrowser.clearChecked()
        page.pageStack.pop()
    }

    Connections {
        target: fileBrowser
        onOpenFailed: picker.showInfo(i18n.t("symbisend.history.cannotOpenFolder"))
        onFolderChanged: list.positionViewAtBeginning()
    }

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.back() }
        ToolButton {
            enabled: fileBrowser.checkedCount > 0
            text: (fileBrowser.checkedCount > 0
                   ? i18n.t("general.add") + " (" + fileBrowser.checkedCount + ")"
                   : i18n.t("general.add")) + i18n.rev
            onClicked: page.addChecked()
        }
    }

    PageHeader {
        id: header
        // Deep paths: the end (the current folder) is what matters.
        elide: fileBrowser.atRoot ? Text.ElideRight : Text.ElideLeft
        text: fileBrowser.atRoot ? i18n.t("symbisend.picker.selectFiles") + i18n.rev
                                 : fileBrowser.folderText
    }

    CheckedSummary {
        id: summary
        anchors.top: header.bottom
        count: fileBrowser.checkedCount
        sizeText: fileBrowser.checkedSizeText
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: summary.bottom; bottom: parent.bottom }
        clip: true
        model: fileBrowser

        delegate: FolderRow {
            width: list.width
            isDir: model.isDir
            name: model.name
            details: model.isDir ? model.modifiedText
                                 : model.sizeText + (model.modifiedText != "" ? " · " + model.modifiedText : "")
            // Folders open, files toggle their check mark.
            onClicked: {
                if (model.isDir)
                    fileBrowser.open(index)
                else
                    fileBrowser.toggle(index)
            }

            // Shows the model's state only: the MouseArea on top keeps
            // CheckBox from toggling itself (that would break the binding).
            CheckBox {
                visible: !model.isDir
                checked: model.checked

                MouseArea {
                    anchors { fill: parent; margins: -12 }
                    onClicked: fileBrowser.toggle(index)
                }
            }
        }
    }

    ScrollDecorator { flickableItem: list }

    Label {
        anchors.centerIn: list
        visible: list.count === 0
        color: ui.mutedColor
        text: i18n.t("assetPicker.emptyList") + i18n.rev
    }
}
