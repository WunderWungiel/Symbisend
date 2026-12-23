// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 1.1
import com.nokia.meego 1.0

// LocalSend's file name dialog, for a file on the Options page: openFor() with
// its row in `receiveFiles`. Confirm is greyed out while the name isn't
// usable, with the reason below the field.
InputSheet {
    id: root

    property int row: -1
    property string originalName
    property string errorText

    function openFor(fileRow, original, current) {
        row = fileRow
        originalName = original
        nameField.text = current
        errorText = receiveFiles.nameError(current)
        open()
    }

    titleText: i18n.t("dialogs.fileNameInput.title") + i18n.rev
    valid: errorText == ""
    onAccepted: {
        // Another file may have got this name meanwhile.
        if (!receiveFiles.rename(row, nameField.text))
            picker.showInfo(receiveFiles.nameError(nameField.text))
    }

    Label {
        width: parent.width
        textFormat: Text.PlainText
        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        text: i18n.t("dialogs.fileNameInput.original", { original: root.originalName }) + i18n.rev
    }
    TextField {
        id: nameField
        width: parent.width
        errorHighlight: root.errorText != ""
        inputMethodHints: Qt.ImhNoPredictiveText
        onTextChanged: root.errorText = receiveFiles.nameError(text)
    }
    Label {
        width: parent.width
        visible: root.errorText != ""
        font.pixelSize: ui.fontSmall
        color: ui.warningColor
        text: root.errorText
    }
}
