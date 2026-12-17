# Reverse Engineering Receipts & Binary Verification

This document records exact virtual addresses, NE segment:offset coordinates, disassembly findings, and unpacking procedures used to verify every protocol constant and rebuilt DLL export in `compuserve-decomp`.

## 1. Archive Unpacking Tooling
- **Apple II ProDOS (`Vidtex_Copy.dsk`):** Standard `.do` 16-sector DOS-order interleave (`[0,14,13,12,11,10,9,8,7,6,5,4,3,2,1,15]`), ProDOS Volume Directory at block 2 (`/VIDTEX`, 28 files, `VIDTEX.II` 26,447 B @ `$4000`).
- **InstallShield v2 (`65 5D 13 8C 08 01 03 00`, WinCIM 1.4) & v3 (`13 5D 65 8C 3A 01 02 00`, WinCIM 2.0.1 / CS 2.6 / CS 3.0.1 / NetLauncher):** Unpacked cleanly via `tools/unpack_ishield.py` + `libdynamite` (PKWARE DCL explode).
- **Wise Installation Wizard (`SetupCS2000.exe`):** Inner 32-bit Wise stub starts at file offset `0x1280`; overlay begins at `+0x3A00`; Wise script is raw-deflate stream #1 at `ov+0x0013BC` (84,974 B decompressed); payload base calibrates to `ov+0x1A8E5`, yielding 262 CRC32-verified PE files.

## 2. Exact Binary Receipts

| Finding | Retail Binary | Exact Location | Verified Detail |
|---|---|---|---|
| VIDTEX v4.1 ESC-I ID | `VIDTEX.II` (1985) | `$49FD` (file `+0x09FD`) | `#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB` |
| VIDTEX v4.1 Banner | `VIDTEX.II` (1985) | `$975C` | `CompuServe VIDTEX V4.1 02/25/85` |
| `GOCSERVE.EXE` IPC Msg | `GOCSERVE.EXE` (2.0.1) | `seg1:0x1564` | `PostMessage(hwnd, 0x7F0D, atom, 0)` (`WM_CIM_GO`) |
| `GOCSERVE.EXE` Launch Flag | `GOCSERVE.EXE` (2.0.1) | `DS:0x0056..0x0082` | `"GO\0Window\0cim:main\0Executable\0wincim.exe\0 +\0"` |
| `CONENCRYPT` / `CONDECRYPT` | `CCTC230.DLL` (2.0.1) | `seg20:0692`, `0700`, `0784` | 24-byte block XOR `(key[i%17] \| 0x80)` -> `"%2.2X"` |
| `CONENCRYPT` 17-byte Key | `CCTC230.DLL` / `cctn240c.dll` | `DS:0x0B1A` / `0x4DD78` | `"F}G!m{6~c[u>:o]w+"` (identical Win16 & Win32) |
| ESC-I Checksum Format | `CCTC230.DLL` (2.0.1) | `seg20:048C`, `DS:0x0B04` | Unsigned 16-bit byte sum formatted with `"%u\r"` |
| HMI Logon Switch | `CCTC230.DLL` / `cctn240c.dll` | `DS:0x0A28` / `0x4DB3C` | `";HMI*PC3"` |
| Winsock Gateway Host | `CCTC230.DLL` / `cctn240c.dll` | `DS:0x10B8` / `0x4E748` | `"Gateway.CompuServe.com"`, default timeout `0x14` (20s) |
| B+ `ENQ` Response | `CCTC230.DLL` (2.0.1) | `seg15:0AF6` (`BPSEENENQ`) | Sends `0x10 0x2B 0x2B 0x10 ('0'+seq)` |
| B+ Sequence & Window | `CCTC230.DLL` (2.0.1) | `seg15:0D8E`, `seg15:0DE3` | `seq = (seq + 1) % 10`, 5-slot ring window |
| B+ 8-bit Checksum | `CCTC230.DLL` (2.0.1) | `seg15:0084`, `DS:0x18E8` | Mode 0, `seed = 0x0000`, rotate-left-with-carry + add-with-carry |
| B+ CRC-16-CCITT (MSB) | `CCTC230.DLL` (2.0.1) | `seg15:0106`, `seg46:0044` | Mode 1, `seed = 0xFFFF`, poly `0x1021` (`0000, 1021, 2042...`) |
| B+ CRC-16-CCITT (Refl) | `CCTC230.DLL` (2.0.1) | `seg15:0184`, `seg46:0244` | Mode 2, `seed = 0xFFFF`, poly `0x8408` (`0000, 1189, 2312...`) |
| HMI Packet Header | `CCTC230.DLL` (2.0.1) | `seg27:00CA` (`HMIINITPACKET`) | `buf[0] = cap_id`, `buf[1] = pti`, `len = 2` |
| HMI `XCOUNT` Varint | `CCTC230.DLL` (2.0.1) | `seg27:01B0`, `seg27:0A40` | 1B if `<0x80`, else `(v&0x7F)\|0x80`, `v>>7` |
| HMI `COUNT24` | `CCTC230.DLL` (2.0.1) | `seg27:01F8`, `seg27:0A88` | 3-byte unsigned LE integer |
| HMI `DATE` / `TIMESTAMP4` | `CCTC230.DLL` (2.0.1) | `seg27:0386`, `seg27:0326` | DOS packed bitfields `(y<<9)\|(m<<5)\|d` and `(h<<11)\|(m<<5)\|s2` |
| HMI `SIXBIT` Codec | `CCTC230.DLL` (2.0.1) | `seg28:0000`, `031E`, `06F8` | 24-bit 4-char LSB packing (`c-0x20`), escapes `\ # ^ $ %` |
| HMI CAP/PTI Table | `CCT240C.DLL` (CS 2.6) | 164 calls across `seg26..54` | `DAP=1`, `EMP=2`, `FAP=3`, `NSP=6`, `DPP=10`, `RTC=parent` |
| CSi 3.0 Terminal ID | `TERMIN.DLL` (CS 3.0.1) | `.rdata`/`.data` | `#IBXVIS1,PB,DT,CA,GF` |
| CSi 3.0 News Fixer | `K.EXE` (CS 3.0.1) | `0x00401000` + `.data` | Cleans `software\classes\news\shell\open\command` (`url.dll`) |
| CS 2000 Launcher | `cs.exe` (CS 2000 v5.0) | `0x00401000..0x004011F4` | Mutex `_AOLStart_AppMutex`, `[WCS2000] ClearRun`, launches `wcs2000.exe` |
| CS 2000 Main Exports | `wcs2000.exe` (v5.0) | PE Export Table (`4` exports) | `AolMDIClientProc`, `AolMDIFrameProc`, `FrameToolbarProc`, `ToolMsgHandler` |

## 3. Automated Verification Commands
```bash
python3 tools/verify_reference.py       # Hash-checks all 7 retail baselines
python3 tools/cis_inspect.py <path>     # Inspects ProDOS .dsk, Win16 NE, and Win32 PE
python3 tools/check_export_parity.py    # Audits 139/139 exact PE exports across 16 Win32 binaries
```
