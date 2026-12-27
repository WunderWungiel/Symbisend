// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.symbian 1.1
import "../common"

PageStackWindow {
    id: window
    showStatusBar: true
    // The main page uses its own bottom TabBar instead of the toolbar; only
    // pushed pages (e.g. Log) need the real toolbar for their back button.
    // Pages with their own back button at the top (ownBackButton) hide it too.
    showToolBar: pageStack.depth > 1
                 && !(pageStack.currentPage && pageStack.currentPage.ownBackButton)
    // Light theme = the inverted Symbian style (background, status bar,
    // toolbar); the pages bind their components to it themselves.
    platformInverted: settings.theme == "light"

    initialPage: Page {
        id: mainPage

        // Never shown (showToolBar is false on this page), but required: for a
        // page without tools the ToolBar shrinks itself to height 0, and the
        // next pushed page's tools then get height 0 too - no back button.
        tools: ToolBarLayout {}

        TabGroup {
            id: tabGroup
            anchors { top: parent.top; left: parent.left; right: parent.right; bottom: tabBar.top }
            currentTab: receiveTab

            ReceivePage {
                id: receiveTab
                onLinkRequested: mainPage.pageStack.push(Qt.resolvedUrl("ReceiveLinkPage.qml"))
                onHistoryRequested: mainPage.pageStack.push(Qt.resolvedUrl("HistoryPage.qml"))
            }
        }

        // The other tabs come right after startup, or when first tapped.
        LazyItem {
            id: sendTab
            container: tabGroup
            source: Qt.resolvedUrl("SendPage.qml")
        }
        Binding {
            target: sendTab.item
            property: "currentTab"
            value: tabGroup.currentTab === sendTab.item
        }
        Connections {
            target: sendTab.item
            onDeviceInfoRequested: mainPage.pageStack.push(Qt.resolvedUrl("DeviceDetailsPage.qml"),
                                                           { fingerprint: fingerprint })
            onEditSelectionRequested: mainPage.pageStack.push(Qt.resolvedUrl("SelectionPage.qml"))
            onFileBrowserRequested: mainPage.pageStack.push(Qt.resolvedUrl("FileBrowserPage.qml"))
            onGalleryRequested: mainPage.pageStack.push(Qt.resolvedUrl("GalleryPage.qml"))
            onTextRequested: mainPage.pageStack.push(Qt.resolvedUrl("SendTextPage.qml"))
            onFavoritesRequested: {
                var favourites = mainPage.pageStack.push(Qt.resolvedUrl("FavoritesPage.qml"))
                favourites.sendRequested.connect(sendTab.item.sendToFavorite)
            }
        }

        LazyItem {
            id: settingsTab
            container: tabGroup
            source: Qt.resolvedUrl("SettingsPage.qml")
        }
        Connections {
            target: settingsTab.item
            onAboutRequested: mainPage.pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            onLogRequested: mainPage.pageStack.push(Qt.resolvedUrl("LogPage.qml"))
        }

        // Plain TabBar: rectangular tabs with separators, no button outlines
        // (TabButtons outside a ButtonRow use the tab-bar graphics).
        TabBar {
            id: tabBar
            platformInverted: window.platformInverted
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }

            TabButton { tab: receiveTab; iconSource: "toolbar-home"; platformInverted: window.platformInverted }
            TabButton {
                tab: sendTab.item
                iconSource: "toolbar-share"
                platformInverted: window.platformInverted
                onClicked: tabGroup.currentTab = sendTab.get()
            }
            TabButton {
                tab: settingsTab.item
                iconSource: "toolbar-settings"
                platformInverted: window.platformInverted
                onClicked: tabGroup.currentTab = settingsTab.get()
            }
        }
    }

    // Creates what is likely needed soon, one at a time, once the first page
    // is on the screen.
    Timer {
        property int next: 0
        interval: 700
        repeat: true
        running: true
        onTriggered: {
            var items = [sendTab, receiveDialog, settingsTab]
            items[next].get()
            next += 1
            if (next == items.length)
                stop()
        }
    }

    // Incoming transfers, wherever the user is in the app.
    LazyItem {
        id: receiveDialog
        source: Qt.resolvedUrl("ReceiveDialog.qml")
    }
    Connections {
        target: receiveDialog.item
        onOptionsRequested: {
            var options = pageStack.push(Qt.resolvedUrl("ReceiveOptionsPage.qml"))
            options.finished.connect(window.showReceiveDialog)
        }
    }

    LazyItem {
        id: openFileDialog
        source: Qt.resolvedUrl("OpenFileDialog.qml")
    }

    function showReceiveDialog() {
        receiveDialog.get().open()
    }

    Connections {
        target: receiver
        // "request" is the normal way in. Quick save and link auto accept skip
        // it and start at "receiving", or at "failed" if the download folder
        // can't be created. Failures also bring it back if it was closed.
        // open() does nothing if the dialog is already open.
        onStateChanged: {
            if (receiver.state == "request" || receiver.state == "receiving"
                    || receiver.state == "failed" || receiver.state == "finishedWithErrors")
                receiveDialog.get().open()
            else if (receiver.quickSaved)
                openFileDialog.get().openFor(receiver.lastFilePath)
        }
    }
}
