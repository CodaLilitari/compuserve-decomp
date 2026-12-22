# The original releases (`1985` to `1999`)

What is in the seven archives that this project studies, and how the programs changed. `tools/verify_reference.py` compares your copies with the fingerprints. [Unpacking](REVERSE_ENGINEERING.md#unpacking-the-originals) takes one command. None of the files is in this repository.

![From VIDTEX to CompuServe 2000](screenshots/eras-evolution.png)

## The archives

| # | Era / Product | Year | Platform / Format | Archive | Size | SHA-256 |
|---|---|---|---|---|---:|---|
| 1 | **CompuServe VIDTEX v4.1** | 1985 | Apple II ProDOS (6502) | `Vidtex_Copy.dsk` | 143,360 B | `de6f6cbcdbc3b2650db69caa9251aa2dc667c6ebc5d40d093459b67fd6e800ca` |
| 2 | **WinCIM 1.4** | 1995 | Windows 3.1 (Win16 NE, ISv2) | `WINCIM-v1.4.zip` | 1,360,609 B | `275c33c9312e823ec742e2718319d3ad606d236c4dff8ab28112ba52cc3a3e9f` |
| 3 | **WinCIM 2.0.1** | 1995 | Windows 3.1/95 (Win16 NE, ISv3) | `Compuserve_2.0.1.zip` | 2,783,976 B | `c458b649e5a3618453aa0b4bc941dd23e79a03b78dea4230b70c012715e9d491` |
| 4 | **NetLauncher / SPRY Mosaic 1.00** | 1995 | Windows 3.1 (Win16 NE, ISv3) | `NETLNCH.zip` | 1,187,089 B | `d6f9e440ccc52cfaf55e380c3dce6d3e3d56ece4f2c955e1076589abcb8288fe` |
| 5 | **CompuServe 3.0.1 ("CSi 3.0")**, with WinCIM 2.5 on the same CD | 1996 | Windows 95/NT (Win32 PE, MSVC 4.2) | `CompuServe301and25.iso` | 212,914,176 B | `e8714d109c56f17ff2386a2efc2baf5e873c96d9204395192d43d39f22bf138b` |
| 6 | **CompuServe 2.6**, first of four disks | 1998 | Windows 3.1 (Win16 NE, ISv3) | `CompuServe2.6-Disk1.img` | 1,474,560 B | `4e0a83c96b3b1cdb0a1be0e94a3a291d8572e6fb6ea52b15e473abd122c4f9bf` |
| 7 | **CompuServe 2000 v5.0 (Rev 28.44a)** | 1999 | Windows 95/98 (Win32 PE, Wise) | `SetupCS2000.exe` | 27,529,592 B | `84e95106be70a312c68dd2fbae69ca5827ffd1326167a795d64644f357d27da5` |

## How the programs changed

### VIDTEX 4.1 (1985)

- The disk `/VIDTEX` starts `VIDTEX.SYSTEM` (559 bytes at `$2000`), which loads `VIDTEX.II` (26,447 bytes at `$4000`, "CompuServe VIDTEX V4.1 02/25/85"). Drivers for cards and printers are separate files: `COM.SSC`, `COM.6850`, `COM.MICII`, `VID.VIDEOTERM`, `PRT.GRAPPLER`.
- It answers `ESC I` with `#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB` (`$49FD` in `VIDTEX.II`). `GH` and `GM` are RLE pictures in two sizes, `PB` is the B protocol.

### WinCIM 1.4 (1995)

- `WINCIM.EXE` is one 16-bit program with 109 segments, 175 exports and 1,192,160 bytes. It has its own code for the connection, B+ packets and HMI.
- Beside it: `FC210.DLL` for the Filing Cabinet (90 exports), `TX.DLL` and `TX_RTF.DLL` for formatted text (DBS GmbH, Bremen), `SIGNUP.EXE`, and the small `GOCSERVE.EXE`, which passes a service name to a running WinCIM.

### WinCIM 2.0.1 and NetLauncher (1995)

- WinCIM can use WinSock. A new dialer connects the computer to the Internet through CompuServe: `CID.EXE` with `CIDPPP.DLL` and `CIDRMT.DLL`. NetLauncher adds the browser SPRY AIR Mosaic (`AIRMOS.EXE`).
- The dialer uses a library, `CCTC230.DLL`, with 449 named exports for lines (`SIO`, `NCSI`, `INT14`), B+ (`BP`), scripts and `CONENCRYPT` (`CON`), HMI (`HMI`) and menus (`DAP`). **`WINCIM.EXE` does not use it.** It still has its own code, in segments 87 to 98.
- `GTB230.DLL` reads pictures: 55 named exports for GIF, JPEG, PNG and the screen.

### CompuServe 3.0.1 (1996)

- A new 32-bit program, built with Visual C++ 4.2 and MFC: `CS3.EXE` (805 KB) and `CS3COR.DLL` (669 KB, 4,241 exports by number).
- The libraries moved to 32 bits: `cctn240c.dll` for the connection (375 KB, 663 exports), `GTBN240C.DLL` for pictures (177 KB, 55 exports), `FCFOLD32.DLL` for folders (10 exports) with the program `FCSERV32.EXE`.
- Services became plug-ins with the single export `Register`: `FORMCB.DLL` (forums and CB), `NEWS.DLL`, `TERMIN.DLL` (terminal, answers `ESC I` with `#IBXVIS1,PB,DT,CA,GF`), `DLGPP.DLL` (dialog pages) and `GENERL.DLL`.
- The key of `CONENCRYPT`, the `;HMI*PC3` behind the user name and the address `Gateway.CompuServe.com` are the same as in 1995.

### WinCIM 2.5 and CompuServe 2.6 (Windows 3.1)

- The CD of 3.0.1 also has WinCIM 2.5 for older computers. Its library `CCT240C.DLL` exports **741 functions by name**, for every protocol from menus to conferences. That made it the dictionary for the 32-bit `cctn240c.dll`, whose exports are only numbered.
- Of CompuServe 2.6 we have the first disk only. `WINCIM.EXE` and the connection library are probably on the others.

### CompuServe 2000 5.0 (1999)

- After AOL took over CompuServe's online service, AOL's own client took its place. `wcs2000.exe` is AOL's `WAOL` with another name, and exports `AolMDIClientProc` and `AolMDIFrameProc`. It speaks AOL's P3 and FDO instead of HMI over B+.
- `cs.exe` (20 KB) starts it and keeps a second copy from running with the mutex `_AOLStart_AppMutex`.
- The Wise installer has 499 entries: 497 different files, 287 of them 32-bit programs and libraries, among them `comm.dll`, `csddial.dll`, `sysres.dll`, `iwengx32.dll`, `dragman.dll`, `nls.dll` and the picture decoders `jg*gen.dll`.
