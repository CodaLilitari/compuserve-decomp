# CompuServe Multi-Era Decompilation & Modernization (`1985` – `1999`)

[![CI](https://github.com/CodaLilitari/compuserve-decomp/actions/workflows/ci.yml/badge.svg)](https://github.com/CodaLilitari/compuserve-decomp/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Binary-verified clean-room reverse engineering, decompilation, protocol reconstruction, and modernized C++17 / Win32 restoration of **CompuServe Information Service** across six historic eras — from **1985 Apple II VIDTEX v4.1** and **WinCIM 1.4 / 2.0.1 / 2.6** through **native Win32 CompuServe 3.0.1 ("CSi 3.0")** and **CompuServe 2000 v5.0** — plus a standalone open-source **CompuServe B+ / Host-Micro Interface (HMI) TCP revival server (`cis_server`)**.

![CompuServe 6-Era Clean-Room Lineage](docs/screenshots/eras-evolution.png)

## First launch

Open the rebuilt desktop client. Choose **Browse** and **Use selected artwork** to read matching files from your own copy, **Use built-in artwork** to continue without them, or **Decide later**. Revisit **Help → Artwork** to change the next launch or reset the saved choice. No script is required. VIDTEX opens directly in terminal mode. [See supported files and screenshots](docs/GUI.md).

**For contributors** — [Release-specific GUI parity](AGENTS.md) is a standing requirement. Document the original screen, verify the running client and identify remaining differences.

## Highlights
- **7 unmodified retail baselines hash-verified & unpacked across 6 eras (`1985` – `1999`):** Apple II ProDOS **VIDTEX v4.1** (`1985`), **WinCIM 1.4** (`1995`), **WinCIM 2.0.1** (`1995`), **NetLauncher / SPRY AIR Mosaic** (`1995`), **CompuServe 3.0.1** (`1996`), **CompuServe 2.6** (`1998`), and **CompuServe 2000 v5.0** (`1999`) — unpacked cleanly with our InstallShield v2/v3 (`libdynamite`), ProDOS, and Wise tooling.
- **22 standalone Win32 x86 binaries + portable `cis_server` & `cis_cli` building cleanly** (statically linked MinGW-w64 runtime + MSVC/CMake):
  - **3 100% Instruction-Verified Launchers / Utilities:** `gocserve.exe` (`WM_CIM_GO = 0x7F0D` atom IPC + `wincim.exe +<target>`), `cs.exe` (`_AOLStart_AppMutex` + `[WCS2000] ClearRun`), and `k.exe` (`news:` registry cleaner).
  - **4 Interactive Multi-Era Win32 Clients:** `vidtex.exe` (`1985`), `wincim.exe` (`1995`), `cs3.exe` (`1996`), and `wcs2000.exe` (`1999`).
  - **`139/139` exact ordinal + name PE export parity** across **15 rebuilt Win32 DLLs (`135/135`) + `wcs2000.exe` (`4/4`)** (`gtbn240c.dll` 55/55, `csmedia2.dll` 20/20, `fcfold32.dll` 10/10, `csiras.dll` 9/9, `formcb.dll`/`news.dll`/`termin.dll`/`dlgpp.dll`/`generl.dll` 1/1 each, `raschk32.dll` 2/2, `smmccta.dll` 2/2, `dragman.dll` 27/27, `csddial.dll` 2/2, `iwengx32.dll` 2/2, `sysres.dll` 1/1, `wcs2000.exe` 4/4), continuously audited by `tools/check_export_parity.py`.
- **Binary-verified CompuServe wire stack (`libcis_core`):**
  - **`CONENCRYPT` / `CONDECRYPT`:** Verified 17-byte key `"F}G!m{6~c[u>:o]w+"` (identical in Win16 `CCTC230.DLL DS:0x0B1A` and Win32 `cctn240c.dll 0x4DD78`) + `CONSENDESCIRESPONSE` ESC-I checksum (`%u\r`).
  - **CompuServe B / Quick-B / B+ Transport:** `ENQ` -> `DLE '+' '+' DLE '0'`, DLE control-byte quoting, 5-slot window, and all 3 retail integrity modes (`seg15:0084` 8-bit checksum, `seg15:0106` CRC-16-CCITT `0x1021`, `seg15:0184` reflected CRC-16 `0x8408`).
  - **Host-Micro Interface (HMI) & 7 CAPs:** Extracted 164 `HMIINITPACKET` calls from retail `CCT240C.DLL` (743 named exports) recovering `CAP` IDs (`Core 0x00`, `DAP 0x01`, `EMP 0x02`, `FAP 0x03`, `NSP 0x06`, `DPP 0x0A`, `RTC` parent), `XCOUNT`/`COUNT24`/DOS `TIMESTAMP4`, and PDP-10 **SIXBIT** (`seg28`) text packing.
  - **CompuServe Graphics & Local Formats:** Clean-room **VIDTEX RLE** (`ESC G M/H`) and **GIF87a/89a** LZW codecs + exact byte-for-byte **WinCIM `CABINET.DAT`, `FAVORITE.DAT`, and `QUOTES.DAT`** parsers/writers verified directly against retail WinCIM 2.0.1 files (including decoding retail `0003121G.000` 424×276 GIF87a!).

## Desktop previews

See the [per-release GUI checklist](docs/GUI_PARITY.md) and [WinCIM mail walkthrough](docs/GUI.md#mail-and-filing-cabinet). Try Reply, reopen a draft in the Out-Basket, then choose File It and browse the copy with Ctrl+F. Mail stays in memory until the preview closes.

| WinCIM 2.0.1 · Read Mail | Create Mail |
| --- | --- |
| ![Reading sample mail](docs/screenshots/desktop-read.png) | ![Editing a local reply](docs/screenshots/desktop-compose.png) |

Use [WinCIM desktop preferences](docs/GUI.md#desktop-preferences-and-terminal-emulation) to customize the ribbon or assign Alt+1 to a local Weather command. The artwork window also accepts the optional 2.0.1 `CIMICONS.DLL` for 16 extra icons.

| Customize Ribbon | Terminal Emulation |
| --- | --- |
| ![Choose an icon, activity and slot](docs/screenshots/desktop-ribbon.png) | ![Weather opened with Alt+1](docs/screenshots/desktop-terminal.png) |

In WinCIM 2.0.1 press **Ctrl+E** for [Executive News](docs/GUI.md#executive-news). Browse the sample folder, mark a story with Space, then use **Stories → Retrieve Marked Stories → Get All**. Reopen the copy in the Filing Cabinet with **Ctrl+F**. The stories and folders last for this session.

| Executive News | Marked story preview |
| --- | --- |
| ![Select a personal or public folder](docs/screenshots/desktop-news-folders.png) | ![Preview before filing](docs/screenshots/desktop-news-marked-preview.png) |

Start any client without arguments for the interactive interface. The [desktop guide](docs/GUI.md) covers navigation, historical evidence, limitations, and optional local artwork for all three graphical clients. The demo runs on loopback. The original engineering views remain available under [diagnostics](docs/SCREENSHOTS.md).

| WinCIM 2.0.1 | CompuServe 3.0.1 |
|---|---|
| ![Explore Services](docs/screenshots/desktop-wincim.png) | ![Home Desktop](docs/screenshots/desktop-csi.png) |
| VIDTEX 4.1 | CompuServe 2000 |
| ![Terminal](docs/screenshots/desktop-vidtex.png) | ![Main Menu](docs/screenshots/desktop-2000.png) |

![CompuServe Clean-Room Architecture](docs/screenshots/architecture-graph.png)

## Clean-Room & Legal Policy
- **Zero original CompuServe, H&R Block, SPRY, or AOL binaries, installers, `.hlp` files, `.wav` sounds, fonts, or art assets are committed to this repository.**
- Reference archival downloads live strictly under `reference/` (gitignored) and are verified locally via `tools/verify_reference.py` (`7/7` baselines listed in [docs/ERAS_EVOLUTION.md](docs/ERAS_EVOLUTION.md)).

## Documentation Index
| Document | Contents |
|---|---|
| [docs/ERAS_EVOLUTION.md](docs/ERAS_EVOLUTION.md) | Complete 6-era (`1985`–`1999`) binary archaeology, SHA-256 baselines, and architectural evolution |
| [docs/PROTOCOLS.md](docs/PROTOCOLS.md) | Wire specifications for `;HMI*PC3`, ESC-I, `CONENCRYPT`, B+ (all 3 CRC/checksum modes), HMI CAP/PTI tables, SIXBIT, RLE/GIF, and `CABINET.DAT`/`FAVORITE.DAT` |
| [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md) | Reproducible binary receipts (VAs, NE `seg:offset` coordinates, unpackers, and parity commands) |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Layered system diagram, module roles, and dynamic DLL integration |
| [docs/DECOMP_STATUS.md](docs/DECOMP_STATUS.md) | Binary, DLL (`139/139` parity), and test ledger |
| [docs/SCREENSHOTS.md](docs/SCREENSHOTS.md) | Live Wine 10 + Xvfb captures across all 4 Win32 eras and reproduction steps |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Clean-room rules, RE workflow, and build/CI expectations |

## Quick Start

### 1. Build & Run Host Unit + Live B+/HMI TCP Loopback Tests (Linux / macOS / Windows)
```bash
cmake -S . -B build-host -GNinja
cmake --build build-host
ctest --test-dir build-host --output-on-failure -V
```

### 2. Run the Standalone CompuServe Revival Server & CLI Client
```bash
# Quick self-contained loopback demo
./build-host/cis_cli --demo

# Or run cis_server + cis_cli in separate terminals
./build-host/cis_server --host 127.0.0.1 --port 4144
./build-host/cis_cli --host 127.0.0.1 --port 4144 --user 70000,1234
```

### 3. Cross-Compile All 22 Standalone Win32 x86 Binaries (Linux via MinGW-w64)
```bash
sudo apt-get install -y cmake ninja-build g++-mingw-w64-i686
cmake -S . -B build-win32 -GNinja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake
cmake --build build-win32
```

### 4. Local Reference & PE Export Parity Verification (Optional — Requires Local Archival Baselines)
```bash
python3 tools/verify_reference.py       # Verifies all 7/7 unmodified retail baselines
python3 tools/check_export_parity.py    # Audits 139/139 exact ordinal+name PE exports across 16 binaries
```

## Related Sister Projects
- **[CodaLilitari/netmeeting-decomp](https://github.com/CodaLilitari/netmeeting-decomp)** — Decompilation & modernization of Microsoft NetMeeting 3.01 (`4.4.3399.0`).
- **[CodaLilitari/msn-messenger-decomp](https://github.com/CodaLilitari/msn-messenger-decomp)** — Multi-era decompilation & modernization of MSN Messenger 5.0–7.5 & Windows Live Messenger 8.5–2012.
- **[CodaLilitari/OpenVChat](https://github.com/CodaLilitari/OpenVChat)** — Clean-room reverse engineering and 64-bit SDL3 restoration of Microsoft V-Chat 2.0.

## Provenance
Initiated by Richard Andrei Pemberton (`Coda Lilitari`) with multi-era binary reverse-engineering, protocol reconstruction, Win32 DLL parity, and verification tooling by `Vespera (Antigravity, Google DeepMind)`.
