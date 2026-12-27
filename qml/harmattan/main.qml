// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import com.nokia.extras 1.0
import "../common"
import "../common/utils.js" as Utils

// The UI for MeeGo Harmattan (Nokia N9). The same pages as the Symbian UI in
// ../symbian, built from the MeeGo components. See docs/qml-api.md for the
// C++ side.
PageStackWindow {
    id: window

    showStatusBar: true
    showToolBar: true

    Ui { id: ui }

    Binding {
        target: theme
        property: "inverted"
        value: ui.dark
    }

    // Opens our folder browser; callback(path) gets the chosen folder.
    function pickFolder(startPath, callback) {
        var picker = pageStack.push(Qt.resolvedUrl("FolderPickerPage.qml"), { startPath: startPath })
        picker.picked.connect(callback)
    }

    function showReceiveDialog() {
        receiveDialog.get().show()
    }

    initialPage: Page {
        id: mainPage

        tools: ToolBarLayout {
            ButtonRow {
                platformStyle: TabButtonStyle {}
                TabButton { tab: receiveTab; iconSource: ui.themeIcon("toolbar-home") }
                TabButton {
                    tab: sendTab.item
                    iconSource: ui.themeIcon("toolbar-share")
                    onClicked: tabGroup.currentTab = sendTab.get()
                }
                TabButton {
                    tab: settingsTab.item
                    iconSource: ui.themeIcon("toolbar-settings")
                    onClicked: tabGroup.currentTab = settingsTab.get()
                }
            }
        }

        TabGroup {
            id: tabGroup
            currentTab: receiveTab

            ReceivePage {
                id: receiveTab
                onLinkRequested: window.pageStack.push(Qt.resolvedUrl("ReceiveLinkPage.qml"))
                onHistoryRequested: window.pageStack.push(Qt.resolvedUrl("HistoryPage.qml"))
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
            onDeviceInfoRequested: window.pageStack.push(Qt.resolvedUrl("DeviceDetailsPage.qml"),
                                                         { fingerprint: fingerprint })
            onEditSelectionRequested: window.pageStack.push(Qt.resolvedUrl("SelectionPage.qml"))
            onFileBrowserRequested: window.pageStack.push(Qt.resolvedUrl("FileBrowserPage.qml"))
            onGalleryRequested: window.pageStack.push(Qt.resolvedUrl("GalleryPage.qml"))
            onTextRequested: window.pageStack.push(Qt.resolvedUrl("SendTextPage.qml"))
            onFolderRequested: window.pickFolder("", function(path) { selection.addFolder(path) })
            onFavoritesRequested: {
                var favourites = window.pageStack.push(Qt.resolvedUrl("FavoritesPage.qml"))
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
            onAboutRequested: window.pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            onLogRequested: window.pageStack.push(Qt.resolvedUrl("LogPage.qml"))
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
        onVerifyRequested: verifyDialog.get().openFor(fingerprint)
        onOptionsRequested: {
            var options = window.pageStack.push(Qt.resolvedUrl("ReceiveOptionsPage.qml"))
            options.finished.connect(window.showReceiveDialog)
        }
    }

    LazyItem {
        id: verifyDialog
        source: Qt.resolvedUrl("VerifyDialog.qml")
    }

    LazyItem {
        id: openFileDialog
        source: Qt.resolvedUrl("OpenFileDialog.qml")
    }

    Connections {
        target: receiver
        // "request" is the normal way in. Quick save and link auto accept skip
        // it and start at "receiving", or at "failed" if the download folder
        // can't be created. Failures also bring it back if it was closed.
        onStateChanged: {
            if (receiver.state == "request" || receiver.state == "receiving"
                    || receiver.state == "failed" || receiver.state == "finishedWithErrors")
                receiveDialog.get().show()
            else if (receiver.quickSaved)
                openFileDialog.get().openFor(receiver.lastFilePath)
        }
    }

    // picker.showInfo(), from QML or C++.
    InfoBanner {
        id: infoBanner
        z: 20000
        topMargin: 44 // below the status bar
    }
    Connections {
        target: picker
        onInfoRequested: {
            infoBanner.text = Utils.autoText(text)
            infoBanner.show()
        }
    }
}
