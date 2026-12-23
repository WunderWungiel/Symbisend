# Symbisend

Symbisend is a [LocalSend](https://localsend.org) client for Nokia phones running
Symbian^3, Anna and Belle, or MeeGo Harmattan (Nokia N9 and N950). It sends and receives files and text to and from any device
running LocalSend (Android, iOS, Windows, macOS, Linux) over your local Wi-Fi network:
no internet connection, no cables, no accounts.

It is written in Qt 4 C++ with a Qt Quick 1.1 UI for each platform, built from that
platform's own Qt Quick Components, and speaks LocalSend protocol v2, including its
encrypted (HTTPS, mutual TLS) mode, so it works with the official apps out of the box.

## Features

- **Discovery** – finds LocalSend devices on the network automatically (multicast, with a
  subnet scan as fallback) and lets them find you.
- **Send** – files, photos and videos from the gallery, whole folders, or a piece of text.
- **Receive** – accept or decline incoming transfers; received items are kept in a history.
- **Favourites** – remember devices you send to often; devices that weren't found
  automatically can be reached by entering their IP address.
- **Receive via link** – anyone with a web browser can upload files to your phone through
  the official LocalSend web page, opened from a link or QR code.
- **Encryption** – HTTPS with self-signed certificates and fingerprint pinning, like the
  official app (can be turned off in Settings).

Not yet implemented: *Share via link* (sending to a browser).

## Requirements

- Symbian: a Symbian^3, Anna or Belle phone with Qt 4.7.4 or later and Qt Quick
  Components 1.1 (tested on the Nokia 808 PureView, Belle, Qt 4.8).
- MeeGo Harmattan: a Nokia N9 or N950 with MeeGo 1.2.
- The [Qt TLS patch](https://nnproject.cc/qtls) (OpenSSL 1.0.2u for Qt), which gives Qt
  apps TLS 1.2. Without it Symbisend can't open encrypted connections to other devices,
  because the official apps require TLS 1.2, so sending and looking for devices fail.
  Receiving still works (Symbisend's server has its own TLS).
  The *system* [TLS patch](https://nnproject.cc/tls) is for native and Java apps and
  isn't needed.
- The phone and the other device on the same Wi-Fi network.

## Building

Symbisend is built on Windows with the old Nokia **Qt SDK**: its Symbian target (Qt 4.7.4,
GCCE, expected at `C:\QtSDK\Symbian\SDKs\Symbian3Qt474`) and its Harmattan target (MADDE,
expected at `C:\QtSDK\Madde`). Edit the paths in the build scripts if yours are elsewhere.

```bat
git clone --recurse-submodules https://github.com/WunderWungiel/Symbisend.git
cd Symbisend
build_symbian.bat            :: release build
build_symbian.bat debug      :: debug build
build_harmattan.bat          :: MeeGo Harmattan
```

If you cloned without `--recurse-submodules`, run `git submodule update --init` first
(mbedTLS lives in a submodule).

### MeeGo Harmattan

The result is **`symbisend_<version>_armel.deb`** in the repository root. The sources are
copied to `build-harmattan/` and built there, apart from the Symbian build. Copy the package
to the phone and open it (with *Allow installations from non-Store sources* turned on in
Settings → Applications → Installations), or install it as root with
`dpkg -i symbisend_*_armel.deb`.

### Symbian

The result is an unsigned **`Symbisend.sis`** in the repository root. Copy it to the phone
and install it. Notes:

- The build is in-source only (Qt 4.7 with sbsv2 doesn't support shadow builds), so
  generated files (`Makefile`, `*.mmp`, `moc_*.cpp`, …) appear in the repository root;
  they are gitignored.
- The package is deliberately left unsigned: the app uses capabilities that a self-signed
  certificate cannot grant. The phone has to allow installing unsigned packages.

### Building from Qt Creator

You can also open `Symbisend.pro` in the Qt Creator that comes with the Qt SDK, pick the
**Symbian Device** target (Qt 4.7.4 for Symbian Anna, GCCE) and click Build. To get the
same package as `build_symbian.bat`:

- Leave **Shadow build** off (Projects → Build), because the build only works in-source.
- Under Projects → Run → Deploy → **Create SIS Package**, choose **Not signed**. If
  Qt Creator offers to patch the capabilities, say no. The patch removes
  `ReadDeviceData`, `WriteDeviceData` and `SwEvent`, which the app declares.
- The package is named `Symbisend_unsigned.sis` (the script renames it to `Symbisend.sis`).
- *Run* installs the package over CODA. If that fails, copy the `.sis` to the phone and
  install it by hand.
- All targets (Symbian, Harmattan, Simulator) build in the same folder, so after you
  switch targets, run Clean or qmake again.

## Troubleshooting

Symbisend logs heavily. Check the in-app **Log** page, or the log file in `F:/download/Symbisend/`
(falling back to `E:` or `C:/Data`) on Symbian and `MyDocs/Downloads/Symbisend/` on Harmattan.

## For developers

- `src/` – C++ core (networking, discovery, HTTP/TLS server, sender, receiver, models).
- `qml/symbian/`, `qml/harmattan/` – the UI of each platform; `qml/common/` – what they share
  (images). Compiled into the binary through `qml-<folder>.qrc`.
- `docs/qml-api.md` – the interface between C++ and QML.
- `CLAUDE.md` – architecture and platform constraints in more detail.

## License

Symbisend is free software, licensed under the
[GNU General Public License v3.0 or later](LICENSE). Copyright © 2026 Wunder Wungiel.

## Third-party code

These keep their own licenses; see [`NOTICE`](NOTICE) for details.

- [mbedTLS](https://github.com/Mbed-TLS/mbedtls) 3.6 LTS (Apache-2.0) – server-side TLS,
  `external/mbedtls/`.
- [QR Code generator](https://github.com/nayuki/QR-Code-generator) by Project Nayuki
  (MIT) – `external/qrcodegen/`.
- LocalSend web pages and logo (Apache-2.0, © the LocalSend authors) – `web/`.
- [Material Icons](https://github.com/google/material-design-icons) (Apache-2.0) –
  `fingerprint-icons/`, `qml/common/images/`.

Symbisend is an independent project and is not affiliated with LocalSend.
