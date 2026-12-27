// SPDX-FileCopyrightText: 2026 Wunder Wungiel
// SPDX-License-Identifier: GPL-3.0-or-later

// Functions both UIs use: import "../common/utils.js" as Utils
// A library has no access to the context properties (i18n, settings, ...).
.pragma library

// 75 -> "1:15"
function formatTime(s) {
    var m = Math.floor(s / 60)
    var r = s % 60
    return m + ":" + (r < 10 ? "0" : "") + r
}

// One of the four numbers of an IPv4 address.
function validIpNumber(text) {
    return /^[0-9]{1,3}$/.test(text) && parseInt(text, 10) <= 255
}

function validIp(text) {
    var parts = text.split(".")
    if (parts.length != 4)
        return false
    for (var i = 0; i < 4; ++i) {
        if (!validIpNumber(parts[i]))
            return false
    }
    return true
}

// The address typed in, "" if it isn't one. A hashtag ("#79" or "79") is the
// last number of the IP, after `prefix` ("192.168.1", "" while offline).
function parseAddress(text, isHashtag, prefix) {
    text = text.replace(/^\s+|\s+$/g, "")
    if (!isHashtag)
        return validIp(text) ? text : ""
    var number = text.replace(/^#\s*/, "")
    return prefix != "" && validIpNumber(number) ? prefix + "." + parseInt(number, 10) : ""
}

// LocalSend's device type -> the name in images/device-<name>.svg. Missing or
// unknown means desktop, as in the official app.
function deviceIconName(type) {
    if (type == "mobile" || type == "web" || type == "headless" || type == "server")
        return type
    return "desktop"
}

function indexOf(values, value) {
    for (var i = 0; i < values.length; ++i) {
        if (values[i] == value)
            return i
    }
    return -1
}

// The entry of `names` at the place `value` has in `values`.
function nameOf(values, names, value) {
    var i = indexOf(values, value)
    return i < 0 ? value : names[i]
}

// For text from other devices in a platform component whose Text can't be set
// to Text.PlainText (QueryDialog, InfoBanner): it guesses the format, and
// would show "<b>x</b>" as bold. Escaped, the guess is always rich text, which
// then shows the original characters. Text without tags is left alone.
function autoText(text) {
    if (!/<|&lt;/.test(text))
        return text
    return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/\n/g, "<br>")
}
