# CompuServe Multi-Era Screenshots & Visual Gallery (`1985` – `1999`)

All screenshots below are **live captures of our clean-room rebuilt Win32 x86 binaries** cross-compiled with `i686-w64-mingw32-g++` (statically linked runtime) and executed natively under Wine 10 on a headless Xvfb display (`ffmpeg -f x11grab -draw_mouse 0`). Zero original CompuServe icons, bitmaps, sounds, or binaries are used.

---

## Multi-Era Architectural Lineage (`1985` – `1999`)

![CompuServe 6-Era Lineage](screenshots/eras-evolution.png)

Generated reproducibly from [diagrams/eras-evolution.dot](diagrams/eras-evolution.dot).

---

## 1. CompuServe VIDTEX v4.1 (`1985`) — `vidtex.exe --demo`

![CompuServe VIDTEX v4.1 Terminal & Live 256x192 RLE Graphics](screenshots/vidtex-1985.png)

- Reproduces the 1985 Apple II ProDOS VIDTEX v4.1 experience (`#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB` with verified `CONSENDESCIRESPONSE` sum `2340`), live `ENQ -> DLE++DLE0` B+ handshake, `DAP` Main Menu, `RTC` CB Simulator, Stock Quotes, Weather, and a **live B+-downloaded 256×192 CompuServe RLE graphic (`ESC G H ... ESC G N`)** decoded on the fly by `cis::rle_decode()`.

---

## 2. WinCIM 2.0.1 (`1995`) — `wincim.exe --demo`

![WinCIM 2.0.1 Explore Services, Forums, EasyPlex Mail, CB Simulator & Filing Cabinet](screenshots/wincim-1995.png)

- Registers window class **`cim:main`** and handles live **`WM_CIM_GO = 0x7F0D`** atom broadcasts from our 100%-decompiled `gocserve.exe`.
- Renders the iconic WinCIM 2.0.1 **Explore Services** grid, live **RetroComputing Forum (`FAP CAP 0x03`)**, **EasyPlex Mail (`EMP CAP 0x02`)**, **CB Simulator (`RTC PTI 0xF6`)**, **Filing Cabinet (`CABINET.DAT`)**, Market Quotes, Weather, decoded `GIF87a` badge, and live `CONENCRYPT` (`"F}G!m{6~c[u>:o]w+"`) receipt over localhost TCP B+ CRC-16-CCITT.

---

## 3. CompuServe 3.0.1 / CSi 3.0 (`1996`, Native Win32 PE) — `cs3.exe --demo`

![CompuServe 3.0.1 CSi Win32 Desktop with Live Loaded DLL Plugins](screenshots/csi301-1996.png)

- Dynamically loads our clean-room rebuilt CompuServe 3.0.1 Win32 DLLs (`gtbn240c.dll` 55/55, `fcfold32.dll` 10/10, `formcb.dll`, `news.dll`, `termin.dll`, `dlgpp.dll`, `generl.dll`), enumerates Filing Cabinet folders via `FCF_Connect`/`FCF_Get_First_Folder`, decodes live B+-downloaded RLE & `GIF87a` graphics, and displays live `FAP`, `NSP` AP News Wire, `RTC` CB Simulator, Quotes, and Weather.

---

## 4. CompuServe 2000 v5.0 (`1999`, AOL Bridge) — `wcs2000.exe --demo`

![CompuServe 2000 v5.0 Teal/Navy MDI Workspace & Runtime Modules](screenshots/cs2000-1999.png)

- Exports `wcs2000.exe`'s exact 4 retail PE symbols (`AolMDIClientProc`, `AolMDIFrameProc`, `FrameToolbarProc`, `ToolMsgHandler`), dynamically calls our rebuilt `csddial.dll`, `sysres.dll`, and `dragman.dll` (27/27), and connects live over localhost TCP to the revival gateway.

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

# 2. Capture any era live under headless Xvfb + Wine 10
Xvfb :92 -screen 0 916x600x24 -ac -noreset &
(cd build-win32 && DISPLAY=:92 WINEDEBUG=-all wine64 wincim.exe --demo) &
sleep 4
ffmpeg -y -f x11grab -draw_mouse 0 -video_size 916x600 -i :92 -vframes 1 docs/screenshots/wincim-1995.png

# 3. Regenerate Graphviz diagrams
dot -Tpng -Gdpi=150 docs/diagrams/eras-evolution.dot -o docs/screenshots/eras-evolution.png
dot -Tpng -Gdpi=150 docs/diagrams/architecture.dot   -o docs/screenshots/architecture-graph.png
```
