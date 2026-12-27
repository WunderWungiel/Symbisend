// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0
import com.nokia.extras 1.0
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
        receiveDialog.show()
    }

    initialPage: Page {
        id: mainPage

        tools: ToolBarLayout {
            ButtonRow {
                platformStyle: TabButtonStyle {}
                TabButton { tab: receiveTab; iconSource: ui.themeIcon("toolbar-home") }
                TabButton { tab: sendTab; iconSource: ui.themeIcon("toolbar-share") }
                TabButton { tab: settingsTab; iconSource: ui.themeIcon("toolbar-settings") }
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
            SendPage {
                id: sendTab
                currentTab: tabGroup.currentTab === sendTab
                onDeviceInfoRequested: window.pageStack.push(Qt.resolvedUrl("DeviceDetailsPage.qml"),
                                                             { fingerprint: fingerprint })
                onEditSelectionRequested: window.pageStack.push(Qt.resolvedUrl("SelectionPage.qml"))
                onFileBrowserRequested: window.pageStack.push(Qt.resolvedUrl("FileBrowserPage.qml"))
                onGalleryRequested: window.pageStack.push(Qt.resolvedUrl("GalleryPage.qml"))
                onTextRequested: window.pageStack.push(Qt.resolvedUrl("SendTextPage.qml"))
                onFolderRequested: window.pickFolder("", function(path) { selection.addFolder(path) })
                onFavoritesRequested: {
                    var favourites = window.pageStack.push(Qt.resolvedUrl("FavoritesPage.qml"))
                    favourites.sendRequested.connect(sendTab.sendToFavorite)
                }
            }
            SettingsPage {
                id: settingsTab
                onAboutRequested: window.pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
                onLogRequested: window.pageStack.push(Qt.resolvedUrl("LogPage.qml"))
            }
        }
    }

    // Incoming transfers, wherever the user is in the app.
    ReceiveDialog {
        id: receiveDialog
        onVerifyRequested: verifyDialog.openFor(fingerprint)
        onOptionsRequested: {
            var options = window.pageStack.push(Qt.resolvedUrl("ReceiveOptionsPage.qml"))
            options.finished.connect(window.showReceiveDialog)
        }
    }

    VerifyDialog { id: verifyDialog }

    OpenFileDialog { id: openFileDialog }

    Connections {
        target: receiver
        // "request" is the normal way in. Quick save and link auto accept skip
        // it and start at "receiving", or at "failed" if the download folder
        // can't be created. Failures also bring it back if it was closed.
        onStateChanged: {
            if (receiver.state == "request" || receiver.state == "receiving"
                    || receiver.state == "failed" || receiver.state == "finishedWithErrors")
                receiveDialog.show()
            else if (receiver.quickSaved)
                openFileDialog.openFor(receiver.lastFilePath)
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
