// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// Chooses a folder (`folderBrowser`), as Harmattan has no native picker: to
// send, or to save to. Opened with window.pickFolder(). Tapping a folder opens
// it, the toolbar button takes the folder shown. Back goes one folder up, or
// closes the page at the top.
Page {
    id: page

    // Set when pushed: where to start, "" = MyDocs.
    property string startPath: ""

    signal picked(string path)

    Component.onCompleted: folderBrowser.openPath(startPath)

    function back() {
        if (folderBrowser.atRoot) {
            page.pageStack.pop()
            return
        }
        var from = folderBrowser.up()
        if (from >= 0)
            list.positionViewAtIndex(from, ListView.Center)
    }

    Connections {
        target: folderBrowser
        onOpenFailed: picker.showInfo(i18n.t("symbisend.history.cannotOpenFolder"))
        onFolderChanged: list.positionViewAtBeginning()
    }

    tools: ToolBarLayout {
        ToolIcon { platformIconId: "toolbar-back"; onClicked: page.back() }
        ToolButton {
            text: i18n.t("general.confirm") + i18n.rev
            onClicked: {
                var path = folderBrowser.folder
                page.pageStack.pop()
                page.picked(path)
            }
        }
    }

    PageHeader {
        id: header
        elide: Text.ElideLeft
        text: folderBrowser.folderText
    }

    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        clip: true
        model: folderBrowser

        delegate: FolderRow {
            width: list.width
            isDir: true
            name: model.name
            details: model.modifiedText
            onClicked: folderBrowser.open(index)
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
