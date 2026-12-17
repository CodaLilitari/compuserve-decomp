# CompuServe Multi-Era Lineage (`1985` – `1999`)

This document records the complete binary archaeology of the **7 unmodified retail CompuServe baselines** across **6 architectural eras**, verified locally via `tools/verify_reference.py` (`reference/` is gitignored; zero original binaries or assets are committed).

## Verified Reference Baselines

| # | Era / Product | Year | Platform / Format | Archive | Size | SHA-256 |
|---|---|---|---|---|---:|---|
| 1 | **CompuServe VIDTEX v4.1** | 1985 | Apple II ProDOS (6502) | `Vidtex_Copy.dsk` | 143,360 B | `de6f6cbcdbc3b2650db69caa9251aa2dc667c6ebc5d40d093459b67fd6e800ca` |
| 2 | **WinCIM 1.4** | 1995 | Windows 3.1 (Win16 NE, ISv2) | `WINCIM-v1.4.zip` | 1,360,609 B | `275c33c9312e823ec742e2718319d3ad606d236c4dff8ab28112ba52cc3a3e9f` |
| 3 | **WinCIM 2.0.1** | 1995 | Windows 3.1/95 (Win16 NE, ISv3) | `Compuserve_2.0.1.zip` | 2,783,976 B | `c458b649e5a3618453aa0b4bc941dd23e79a03b78dea4230b70c012715e9d491` |
| 4 | **NetLauncher / SPRY Mosaic 1.00** | 1995 | Windows 3.1 (Win16 NE, ISv3) | `NETLNCH.zip` | 1,187,089 B | `d6f9e440ccc52cfaf55e380c3dce6d3e3d56ece4f2c955e1076589abcb8288fe` |
| 5 | **CompuServe 3.0.1 ("CSi 3.0")** | 1996 | Windows 95/NT (Win32 PE, MSVC 4.2) | `CompuServe301and25.iso` | 212,914,176 B | `e8714d109c56f17ff2386a2efc2baf5e873c96d9204395192d43d39f22bf138b` |
| 6 | **CompuServe 2.6 (Win16 Peak)** | 1998 | Windows 3.1 (Win16 NE, 4 floppies) | `CompuServe2.6-Disk1.img` | 1,474,560 B | `4e0a83c96b3b1cdb0a1be0e94a3a291d8572e6fb6ea52b15e473abd122c4f9bf` |
| 7 | **CompuServe 2000 v5.0 (Rev 28.44a)** | 1999 | Windows 95/98 (Win32 PE, Wise) | `SetupCS2000.exe` | 27,529,592 B | `84e95106be70a312c68dd2fbae69ca5827ffd1326167a795d64644f357d27da5` |

## Architectural Evolution Across Eras

### Era 1: VIDTEX Terminal & RLE Graphics (`1985`)
- Volume `/VIDTEX` (ProDOS) ships `VIDTEX.SYSTEM` (559 B, `$2000`), `VIDTEX.II` (26,447 B, `$4000`, `"CompuServe VIDTEX V4.1 02/25/85"`), and modular loadable comm/video/printer drivers (`COM.SSC`, `COM.6850`, `COM.MICII`, `VID.VIDEOTERM`, `PRT.GRAPPLER`).
- Answers host `ESC I` probes with **`#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB`** (verified at `$49FD` inside `VIDTEX.II`): Apple II VIDTEX v4.1, high/medium CompuServe RLE graphics (`GH`/`GM`), Protocol B (`PB`), Data Transfer (`DT`), and CB Simulator (`CB`).

### Era 2: WinCIM 1.4 (`1995`, InstallShield v2)
- Monolithic 16-bit NE `WINCIM.EXE` (`1,192,160 B`, 109 segments, 175 exports) bundled with `FC210.DLL` (Filing Cabinet, 90 exports), `TX.DLL`/`TX_RTF.DLL` (DBS GmbH Bremen rich-text engine), `SIGNUP.EXE`, and the 10 KB Borland C++ `GOCSERVE.EXE` launcher stub.
- Connection, B+, and HMI code lived inside `WINCIM.EXE` prior to being split into the standalone CompuServe Connection Toolbox DLL.

### Era 3: WinCIM 2.0.1 & NetLauncher (`1995`, InstallShield v3)
- Introduces the modular **CompuServe Connection Toolbox** (`CCTC230.DLL`, 191 KB, **449 named exports**) splitting out `SIO*`, `NCSI*`, `INT14*`, `BP*` (B-Plus), `CON*` (Scripting & `CONENCRYPT`), `HMI*` (Host-Micro Interface), and `DAP*` (Display/Directory Application Protocol).
- Adds CompuServe's own **Graphics Toolbox** (`GTB230.DLL`, 55 named exports: `GIF*`, `JPEG*`, `PNG*`, `VID*`), **CompuServe Internet Dialer** (`CID.EXE`, `CIDPPP.DLL`, `CIDRMT.DLL`), and **SPRY AIR Mosaic** (`AIRMOS.EXE`) to bridge CompuServe dial-up to Winsock TCP/IP (`Gateway.CompuServe.com`).

### Era 4: CompuServe 3.0.1 / CSi 3.0 (`1996`, Native Win32 PE)
- Full 32-bit Windows 95/NT rewrite built with MSVC 4.2 / MFC 4.2 (`CS3.EXE` 805 KB + `CS3COR.DLL` 669 KB with 4,241 ordinal exports).
- Ports the entire Connection Toolbox to Win32 as **`cctn240c.dll`** (375 KB, **663 exports**), Graphics Toolbox as **`GTBN240C.DLL`** (177 KB, **55 stdcall exports**), and Filing Cabinet as **`FCFOLD32.DLL`** (10 exports) + **`FCSERV32.EXE`**.
- Splits CompuServe services into loadable `@1 Register` plugin DLLs: **`FORMCB.DLL`** (Forums & CB Simulator), **`NEWS.DLL`** (News Service Protocol), **`TERMIN.DLL`** (VIDTEX Terminal answering **`#IBXVIS1,PB,DT,CA,GF`**), **`DLGPP.DLL`** (Dialog Page Protocol), **`GENERL.DLL`**, and **`WINCIMR.DLL`**.
- Keeps the exact same `CONENCRYPT` key (`"F}G!m{6~c[u>:o]w+"`), `;HMI*PC3` switch, and `Gateway.CompuServe.com` gateway as Win16 WinCIM.

### Era 5: CompuServe 2.6 for Windows 3.1 (`1998`, Win16 NE Peak)
- The final 16-bit WinCIM maintenance lineage; ships **`cct240c.dll`** with **743 fully named exports**—exposing every high-level CompuServe Application Protocol (`DAP`, `EMP`, `EMI`, `FAP`, `RTC`, `DPP`, `NSP`) by exact symbol name and ordinal, acting as the Rosetta Stone for Win32 `cctn240c.dll`'s ordinal-only table.

### Era 6: CompuServe 2000 v5.0 (`1999`, AOL Acquisition Bridge)
- Distributed via Wise Installation Wizard (`SetupCS2000.exe`, 262 CRC32-verified PE files); completely replaces the HMI/B+ WinCIM engine with AOL's 32-bit P3/FDO client (`WAOL` rebranded as **`wcs2000.exe`**, exporting `AolMDIClientProc` and `AolMDIFrameProc`, launched by 20 KB **`cs.exe`** using mutex `_AOLStart_AppMutex`), alongside `comm.dll`, `csddial.dll`, `sysres.dll`, `iwengx32.dll`, `dragman.dll`, `nls.dll`, and Johnson-Grace ART (`jg*gen.dll`).
