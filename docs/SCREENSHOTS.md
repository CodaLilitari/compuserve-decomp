# Engineering diagnostics (`1985` – `1999`)

For the current interactive interfaces and optional local artwork see [Desktop guide](GUI.md). The archived captures below use the earlier diagnostic views. Pass `--diagnostics` to see them.

All screenshots below are **live captures of our clean-room rebuilt Win32 x86 binaries** cross-compiled with `i686-w64-mingw32-g++` (statically linked runtime) and executed natively under Wine 10 (`wine64 explorer /desktop=Win32,960x640`) on a headless Xvfb display (`ffmpeg -f x11grab -draw_mouse 0`). Zero original CompuServe, H&R Block, SPRY, or AOL icons, bitmaps, sounds, fonts, or binaries are used — all titlebar icons, badges, and RLE/GIF streams are generated clean-room at runtime.

---

## Multi-Era Architectural Lineage (`1985` – `1999`)

![CompuServe 6-Era Lineage](screenshots/eras-evolution.png)

Generated reproducibly from [diagrams/eras-evolution.dot](diagrams/eras-evolution.dot).

---

## 1. CompuServe VIDTEX v4.1 (`1985`) — `vidtex.exe --diagnostics`

![CompuServe VIDTEX v4.1 Terminal & Live 1:1 256x192 RLE Graphics](screenshots/vidtex-1985.png)

- Reproduces the 1985 Apple II ProDOS VIDTEX v4.1 experience (`#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB` with verified `CONSENDESCIRESPONSE` sum `2340`), live `ENQ -> DLE++DLE0` CompuServe B-Protocol handshake, `DAP` Main Menu, `RTC` CB Simulator, MicroQuote stock quotes, Weather, and a **live B-Protocol-downloaded 256×192 CompuServe RLE graphic (`ESC G H ... ESC G N`)** rendered at native 1:1 pixel accuracy via `cis::rle_decode()`.

---

## 2. WinCIM 2.0.1 (`1995`) — `wincim.exe`

| Live Explore Services, Forums, EasyPlex Mail & CB Simulator (`--diagnostics`) | Session Settings, Favorite Places (`FAVORITE.DAT`) & `GO` (`--diagnostics --signon`) |
|---|---|
| ![WinCIM 2.0.1 Main Workspace](screenshots/wincim-1995.png) | ![WinCIM 2.0.1 Sign-On, Favorites & GO](screenshots/wincim-signon-go.png) |

- Registers window class **`cim:main`** and handles live **`WM_CIM_GO = 0x7F0D`** atom broadcasts from our 100%-decompiled `gocserve.exe`.
- **`--diagnostics`** renders the earlier engineering mock-up with its 3×3 grid, live **RetroComputing Forum (`FAP CAP 0x03`, PTI `0x44` headers + PTI `0x2B` bodies)**, **EasyPlex Mail (`EMP CAP 0x02`, PTI `0x23` + PTI `0x27` live body)**, **CB Simulator (`RTC PTI 0xF6`)**, **Filing Cabinet (`CABINET.DAT`)**, Market Quotes, Weather, native 1:1 `64×48` decoded `GIF87a` badge, and live `CONENCRYPT` (`"F}G!m{6~c[u>:o]w+"`) receipt over localhost TCP B+ CRC-16-CCITT.
- **`--diagnostics --signon`** opens a three-window WinCIM 2.0.1 session composition featuring native Win32 **Session Settings & Sign-On** controls with live `ESC-I`, `CONENCRYPT`, `SIXBIT`, and `B+ CRC-16` verification receipts alongside **Favorite Places (`FAVORITE.DAT`, 11 retail-layout records)** and the **`Go` (`WM_CIM_GO = 0x7F0D`)** navigation dialog.

---

## 3. CompuServe 3.0.1 / CSi 3.0 (`1996`, Native Win32 PE) — `cs3.exe`

| CSi 3.0 Desktop with Live Loaded DLL Plugins (`--diagnostics`) | RetroComputing Forum (`FAP`), EasyPlex Mail (`EMP`) & Filing Cabinet (`--diagnostics --forums`) |
|---|---|
| ![CompuServe 3.0.1 CSi Win32 Desktop](screenshots/csi301-1996.png) | ![CompuServe 3.0.1 Forums, Mail & Filing Cabinet](screenshots/csi301-forums-mail.png) |

- **`--diagnostics`** dynamically loads our clean-room rebuilt CompuServe 3.0.1 Win32 DLLs (`gtbn240c.dll` 55/55, `fcfold32.dll` 10/10, `formcb.dll`, `news.dll`, `termin.dll`, `dlgpp.dll`, `generl.dll`), enumerates Filing Cabinet folders via `FCF_Connect`/`FCF_Get_First_Folder`, decodes live B+-downloaded RLE (`128×96` line-preserving 1:2 preview) & `GIF87a` graphics, and displays live `FAP`, `NSP` AP News Wire, `RTC` CB Simulator, Quotes, and Weather.
- **`--diagnostics --forums`** opens a three-window CSi 3.0 productivity suite exercising live **`FAP PTI 0x46`** (posting message `#1003` over localhost TCP), **`FAP PTI 0x44`/`0x2B`** thread reading, **`EMP PTI 0x23`/`0x27`** EasyPlex Mail viewing, and **`fcfold32.dll`** Filing Cabinet inspection (`CABINET.DAT`).

---

## 4. CompuServe 2000 v5.0 (`1999`, AOL Bridge) — `wcs2000.exe --diagnostics`

![CompuServe 2000 v5.0 Teal/Navy MDI Workspace & Runtime Modules](screenshots/cs2000-1999.png)

- Exports `wcs2000.exe`'s exact 4 retail PE symbols (`AolMDIClientProc`, `AolMDIFrameProc`, `FrameToolbarProc`, `ToolMsgHandler`), dynamically calls our rebuilt `csddial.dll`, `sysres.dll`, and `dragman.dll` (27/27), and connects live over localhost TCP to the revival gateway for EasyPlex Mail, Channels, Market Quotes, CB Chat, Weather, and News Wire feeds.

---

## 5. System Architecture Graph

![CompuServe Clean-Room Architecture](screenshots/architecture-graph.png)

Generated reproducibly from [diagrams/architecture.dot](diagrams/architecture.dot).

---

## Reproducing Captures Locally (Linux + Wine 10 + Xvfb)

```bash
# 1. Cross-compile all 22 standalone Win32 binaries
cmake -S . -B build-win32 -GNinja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake
cmake --build build-win32

# 2. Capture any era live under headless Xvfb + Wine 10 virtual desktop
Xvfb :96 -screen 0 960x640x24 -ac -noreset &
(cd build-win32 && DISPLAY=:96 WINEDEBUG=-all wine64 explorer /desktop=Win32,960x640 wincim.exe --diagnostics) &
sleep 5
ffmpeg -y -f x11grab -draw_mouse 0 -video_size 960x640 -i :96 -vframes 1 docs/screenshots/wincim-1995.png

# 3. Additional multi-window captures
#   wincim.exe --diagnostics --signon  -> docs/screenshots/wincim-signon-go.png
#   cs3.exe    --diagnostics --forums  -> docs/screenshots/csi301-forums-mail.png

# 4. Regenerate Graphviz diagrams
dot -Tpng -Gdpi=150 docs/diagrams/eras-evolution.dot -o docs/screenshots/eras-evolution.png
dot -Tpng -Gdpi=150 docs/diagrams/architecture.dot   -o docs/screenshots/architecture-graph.png
```
