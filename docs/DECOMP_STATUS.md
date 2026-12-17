# Decompilation & Export Parity Ledger

## Verified Retail Baselines (`7/7`)
Audited via `python3 tools/verify_reference.py`:
1. `Vidtex_Copy.dsk` — CompuServe VIDTEX v4.1 (Apple II ProDOS, 1985)
2. `WINCIM-v1.4.zip` — WinCIM 1.4 (Win16 NE, InstallShield v2, 1995)
3. `Compuserve_2.0.1.zip` — WinCIM 2.0.1 (Win16 NE, InstallShield v3, 1995)
4. `NETLNCH.zip` — CompuServe NetLauncher / SPRY AIR Mosaic v1.00.c6.07 (1995)
5. `CompuServe301and25.iso` — CompuServe 3.0.1 ("CSi 3.0", Win32 PE, Nov 1996) & WinCIM 2.5
6. `CompuServe2.6-Disk1.img` — CompuServe 2.6 for Windows 3.1 (Win16 NE Peak, 1998)
7. `SetupCS2000.exe` — CompuServe 2000 v5.0 Rev 28.44a (Win32 PE Wise, 1999)

## Standalone Rebuilt Win32 Executables (`7`)
| Binary | Era | Status | Verification |
|---|---|---|---|
| `gocserve.exe` | WinCIM 1.4–3.0.1 | **100% Instruction-Verified Decomp** | `seg1:13F6..16A4`, `WM_CIM_GO = 0x7F0D`, `wincim.exe +<target>` |
| `cs.exe` | CompuServe 2000 v5.0 | **100% Instruction-Verified Decomp** | `0x00401000..0x004011F4`, `_AOLStart_AppMutex`, `[WCS2000] ClearRun` |
| `k.exe` | CompuServe 3.0.1 | **100% Instruction-Verified Decomp** | `0x00401000`, `software\classes\news\shell\open\command` cleaner |
| `vidtex.exe` | VIDTEX v4.1 (1985) | Interactive Win32 Rebuild | Live B+ TCP loopback + native 256×192 CompuServe RLE renderer |
| `wincim.exe` | WinCIM 2.0.1 (1995) | Interactive Win32 Rebuild | `cim:main` class, `WM_CIM_GO = 0x7F0D`, Explore/Forums/Mail/CB/Quotes |
| `cs3.exe` | CompuServe 3.0.1 (1996) | Interactive Win32 Rebuild | Dynamically loads rebuilt `gtbn240c`, `fcfold32`, `formcb`, `news`, `termin`, `dlgpp`, `generl` |
| `wcs2000.exe` | CompuServe 2000 (1999) | Interactive Win32 Rebuild (**4/4 Exports**) | `AolMDIClientProc`, `AolMDIFrameProc`, `FrameToolbarProc`, `ToolMsgHandler` |

## Rebuilt Win32 Export Parity (`135/135` Across 15 DLLs + `4/4` `wcs2000.exe` = `139/139`)
Audited continuously via `python3 tools/check_export_parity.py`:

| DLL | Retail Era | Exports | Parity | Key Functionality |
|---|---|---:|---|---|
| `gtbn240c.dll` | CompuServe 3.0.1 | 55 | **55/55** | Graphics Toolbox (`WGTbx*`, `GIF*` LZW decoder, `JPEG*`, `PNG*`, `VID*` framebuffer) |
| `csmedia2.dll` | CompuServe 3.0.1 | 20 | **20/20** | CompuServe Media API (`CsMedia*`) |
| `fcfold32.dll` | CompuServe 3.0.1 | 10 | **10/10** | Filing Cabinet Folder Manager (`FCF_*` over `CABINET.DAT`) |
| `csiras.dll` | CompuServe 3.0.1 | 9 | **9/9** | Dial-Up Networking / RAS phonebook manager (`@2..@10`) |
| `formcb.dll` | CompuServe 3.0.1 | 1 | **1/1** | `@1 Register` — Forums (`FAP`) & CB Simulator (`RTC`) plugin |
| `news.dll` | CompuServe 3.0.1 | 1 | **1/1** | `@1 Register` — News Service Protocol (`NSP`) plugin |
| `termin.dll` | CompuServe 3.0.1 | 1 | **1/1** | `@1 Register` — VIDTEX Terminal (`#IBXVIS1,PB,DT,CA,GF`) plugin |
| `dlgpp.dll` | CompuServe 3.0.1 | 1 | **1/1** | `@1 Register` — Dialog Page Protocol (`DPP`) plugin |
| `generl.dll` | CompuServe 3.0.1 | 1 | **1/1** | `@1 Register` — General HMI & `DAP` plugin |
| `raschk32.dll` | CompuServe 3.0.1 | 2 | **2/2** | `SIOWinsock16InUse`, `raschk_ThunkData32` |
| `smmccta.dll` | CompuServe 3.0.1 | 2 | **2/2** | `RnaSessGetErrorString`, `RnaSessInitialize` |
| `dragman.dll` | CompuServe 2000 v5.0 | 27 | **27/27** | Full stateful Drag-and-Drop manager (`NewDrag`..`TrackDrag`) |
| `csddial.dll` | CompuServe 2000 v5.0 | 2 | **2/2** | `EnsureOnline`, `SetClientStatus` |
| `iwengx32.dll` | CompuServe 2000 v5.0 | 2 | **2/2** | `IwEngInit`, `_DllMain@12` |
| `sysres.dll` | CompuServe 2000 v5.0 | 1 | **1/1** | `GetResources` |

## Portable Host Tools & Test Suite
- `cis_server`: Standalone open-source CompuServe Gateway + ESC-I + B+ CRC-16-CCITT + Multi-CAP HMI TCP server.
- `cis_cli`: Portable interactive terminal client (`go`, `forum`, `mail`, `cb`, `quotes`, `weather`, `news`).
- `test_cis_core`: Unit tests for `CONENCRYPT`, ESC-I, SIXBIT, all 3 B/B+ checksum/CRC modes, HMI primitives, RLE, GIF87a LZW, and retail WinCIM 2.0.1 byte-for-byte format round-trips (`CABINET.DAT`, `FAVORITE.DAT`, `QUOTES.DAT`, `0003121G.000`).
- `test_cis_loopback`: Full live localhost TCP session across DAP, FAP, EMP, RTC, HMI Quotes/Weather, NSP, and B+ RLE/GIF downloads.
