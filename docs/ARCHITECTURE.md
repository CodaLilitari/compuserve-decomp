# CompuServe Clean-Room Architecture

`compuserve-decomp` restores the CompuServe client, graphics, filing-cabinet, and server architecture across its six historical eras (`1985`–`1999`) in portable C++17 and standalone Win32 x86 binaries.

## Layered System Architecture

```
+-------------------------------------------------------------------------+
|   Standalone Win32 UIs & Launchers        Host Tools & Revival Server   |
|  vidtex.exe | wincim.exe | cs3.exe       cis_server (TCP B+ / HMI)      |
|  wcs2000.exe | gocserve.exe | cs.exe     cis_cli    (Terminal Client)   |
|  k.exe (News URL handler fixer)          test_cis_core / loopback       |
+-------------------------------------------------------------------------+
|              15 Rebuilt Win32 DLLs (135/135 Exact PE Parity)            |
|  CS 3.0.1: gtbn240c(55) csmedia2(20) fcfold32(10) csiras(9) raschk32(2) |
|            smmccta(2) formcb(1) news(1) termin(1) dlgpp(1) generl(1)    |
|  CS 2000:  dragman(27) csddial(2) iwengx32(2) sysres(1)                 |
+-------------------------------------------------------------------------+
|               Portable C++17 Core Library (libcis_core)                 |
|  +--------------+ +-------------+ +-------------+ +------------------+  |
|  |  cis_hmi     | | cis_bplus   | | cis_graphics| |   cis_cabinet    |  |
|  | CAP 1/2/3/6  | | DLE Quoting | | CompuServe  | | CABINET.DAT /IDX |  |
|  | /10/RTC PDUs | | B/B+ CRC16  | | RLE & GIF87 | | FAVORITE /QUOTES |  |
|  +--------------+ +-------------+ +-------------+ +------------------+  |
|  |  cis_crypto (CONENCRYPT / ESC-I) | cis_sixbit (PDP-10 6-bit text) |  |
|  |  cis_session (POSIX / WinSock2 TCP Gateway + Multi-CAP Server)    |  |
+-------------------------------------------------------------------------+
```

## Module Highlights
- **100% Instruction-Verified Launchers & Utilities:**
  - `gocserve.exe` (WinCIM 1.4–2.6/3.0.1 `GO` IPC stub: `WM_CIM_GO = 0x7F0D` atom broadcast or `wincim.exe +<target>`).
  - `cs.exe` (CompuServe 2000 v5.0 launcher: `_AOLStart_AppMutex`, `WIN.INI ClearRun` scrubber, launches `wcs2000.exe`).
  - `k.exe` (CompuServe 3.0.1 `news:` shell handler registry helper).
- **15 Win32 DLLs (`135/135`) + `wcs2000.exe` (`4/4`) = `139/139` Exact Ordinal + Name Parity:**
  - `gtbn240c.dll` wires `GIFCreatePDB@4`/`GIFDecode@12` and `VID*` directly to our clean-room GIF87a/89a LZW and RLE framebuffer codecs.
  - `fcfold32.dll` wires `FCF_*` directly to our clean-room `CABINET.DAT` (`CIM KEYFILE\x1a`) engine.
  - `formcb.dll`, `news.dll`, `termin.dll`, `dlgpp.dll`, `generl.dll` expose `@1 Register` and connect dynamically to `cs3.exe`.
- **Interactive Multi-Era Clients (`--demo` Live Loopback):**
  - `vidtex.exe` (`1985`): Apple II / terminal VIDTEX v4.1 console + native 256×192 CompuServe RLE graphics display.
  - `wincim.exe` (`1995`): Classic WinCIM 2.0.1 Explore desktop, `GO` dialog (`WM_CIM_GO = 0x7F0D`), Forums, EasyPlex Mail, CB Simulator, Stock Quotes, Weather, and Filing Cabinet.
  - `cs3.exe` (`1996`): Native Win32 CompuServe 3.0.1 CSi desktop dynamically loading our rebuilt `gtbn240c.dll`, `fcfold32.dll`, `formcb.dll`, and `termin.dll`.
  - `wcs2000.exe` (`1999`): CompuServe 2000 v5.0 Win32 teal/navy MDI client bridging classic CompuServe content into the AOL P3/FDO era.
