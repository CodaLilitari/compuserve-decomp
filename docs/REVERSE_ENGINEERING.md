# Reverse Engineering Receipts & Binary Verification

This document records exact virtual addresses, NE segment:offset coordinates, disassembly findings, and unpacking procedures used to verify every protocol constant and rebuilt DLL export in `compuserve-decomp`.

## 1. Archive Unpacking Tooling
- **Apple II ProDOS (`Vidtex_Copy.dsk`):** Standard `.do` 16-sector DOS-order interleave (`[0,14,13,12,11,10,9,8,7,6,5,4,3,2,1,15]`), ProDOS Volume Directory at block 2 (`/VIDTEX`, 28 files, `VIDTEX.II` 26,447 B @ `$4000`).
- **InstallShield v2 (`65 5D 13 8C 08 01 03 00`, WinCIM 1.4) & v3 (`13 5D 65 8C 3A 01 02 00`, WinCIM 2.0.1 / CS 2.6 / CS 3.0.1 / NetLauncher):** Unpacked cleanly via `tools/unpack_ishield.py` + `libdynamite` (PKWARE DCL explode).
- **Wise Installation Wizard (`SetupCS2000.exe`):** Inner 32-bit Wise stub starts at file offset `0x1280`; overlay begins at `+0x3A00`; Wise script is raw-deflate stream #1 at `ov+0x0013BC` (84,974 B decompressed); payload base calibrates to `ov+0x1A8E5`, yielding 262 CRC32-verified PE files.

## Local WinCIM 2.0.1 artwork

The opt-in reader in `src/client/classic_ui.inc` uses offsets only after a full-file length and SHA-256 match. The files remain outside the project.

| Input | Bytes | SHA-256 |
| --- | ---: | --- |
| WinCIM 2.0.1 disk 2 EXPLORE.LIB | 44,079 | `780250b98d08b926fd229b3f3aac54ab73bdc5c6190cc468060539ab74985fa3` |
| WinCIM 2.0.1 unpacked WINCIM.EXE | 1,272,992 | `4a264525027b7b8351d5f764f62b1ddec6b09c7cbaa1ebefd7cd8a6528e76ea2` |
| WinCIM 2.0.1 unpacked CIMICONS.DLL | 15,904 | `11a612a4034f6584e85726575edf0d83321b1a2e6a848c1f6306ff2c82e55a35` |

The InstallShield v3 archive contains two uncompressed GIF87a members. File offsets 255 and 9,861 hold 9,606 and 34,097 bytes respectively. The banner uses the first 467 × 45 pixels of the 1868 × 180 image. The 424 × 276 sheet supplies four columns and three populated rows of 106 × 69. Row four is blank.

The NE resource table maps the following RT_ICON identifiers to 768-byte slots. Each holds one 32 × 32 four-bit icon and mask. Offsets are absolute file positions in hexadecimal.

| Controls | IDs in order | File positions |
| --- | --- | --- |
| Frame, Help | 1, 28 | 1210A0, 1261A0 |
| Favorite Places, Find, Explore, Go | 14, 15, 16, 17 | 1237A0, 123AA0, 123DA0, 1240A0 |
| Quotes, Weather, In-Basket, Out-Basket | 18, 19, 20, 21 | 1243A0, 1246A0, 1249A0, 124CA0 |
| Filing Cabinet, Internet Browser, Address Book, Exit | 22, 23, 115, 33 | 124FA0, 1252A0, 1366A0, 1270A0 |

## WinCIM 2.0.1 Services

The verified WINCIM.EXE above supplies the following named NE resources. File positions are absolute. Measurements come from the Win16 menu and dialog templates. The rebuild uses independently written [Win32 controls](../src/client/wincim_services.rc) and [handlers](../src/client/wincim_services.inc). Its operation does not require the original executable.

| Resource | File position | Width × height in dialog units | Evidence |
| --- | --- | --- | --- |
| MAINMENU | `0x10D460` | — | File, Edit, Services, Mail, Special, Window and Help, with Preferences submenu |
| ADDFAVORITE | `0x1175A0` | 188 × 58 | Description and service edits 305 and 306 |
| FINDBOX | `0x117680` | 150 × 44 | Topic control 10 and three buttons |
| FINDRESULTS | `0x117720` | 274 × 117 | Results and favorites lists 97 and 307, Add and Remove 303 and 304 |
| GOTOBOX | `0x117820` | 211 × 44 | Service field 10, OK, Cancel and Help |
| HMIERROR | `0x1178C0` | 206 × 67 | Retry field 10 and Find button 391 |
| OPENFAVORITE | `0x1179A0` | 188 × 58 | Two edits and access count 104 |
| FAVORITEPLACES | `0x117AA0` | 190 × 93 | List 97 with Go, Add, Change, Delete and Close |

The FIND and GO group icons at `0xFD7C0` and `0xFD800` name RT_ICON 15 and 17. The controls reuse those verified handles when provided. Templates specify 8-point Helv. The Win32 version uses 8-point MS Sans Serif, system fonts and centered modal dialogs. Favorite Places originally has a distinct window style. Context-specific menu variants, host responses and original database persistence remain unverified.

## WinCIM 2.0.1 Mail and Filing Cabinet

The matching English unpacked WINCIM.EXE listed [above](#local-wincim-201-artwork) is the source. The Win16 NE resource directory gives the following absolute file offsets for named type 5 dialogs. Sizes are dialog units before font mapping. The [Win32 templates](../src/client/wincim_mail.rc) are authored from control measurements. No original resource section is linked.

| Template | Offset | Size | Control evidence |
| --- | --- | --- | --- |
| MAILPREFS | `0x110AC0` | 168 × 64 | Delete Retrieved Mail 206, File Outgoing Messages 207, Folder 208 |
| NEWFOLDER, CHANGEFOLDER | `0x113BE0`, `0x113C80` | 156 × 44, 156 × 54 | Name field 10 or 205, directory label 207 on Change |
| OUTBASKET | `0x113D60` | 306 × 129 | List 99, five actions including Send and Send All |
| INBASKET, FCFOLDER | `0x113E80`, `0x113F80` | 306 × 129 | Shared list geometry and Open, Delete, Close row |
| FILECABINET | `0x114000` | 174 × 121 | Sizable frame, list 99, six actions on the right |
| FCSELECT, FCSTORE | `0x1140C0`, `0x114160` | 170 × 101, 170 × 114 | Save vs. Store, Move 210 and Copy 211 in the latter |
| READMAIL | `0x114800` | 332 × 154 | From 210, recipient combo 211, overlapping body controls 97 and 87 at (6,46), six actions |
| CREATEMAIL | `0x114A40` | 332 × 149 | Subject 215, format 270/271, body 98 and 88 at (6,41), Out-Basket, Send Now, File It, Cancel and Options |
| RECIPIENTLIST | `0x114C40` | 320 × 134 | TO/CC/BC 212–214, address book 245 and recipient list 99 |
| EMAILOPTIONS | `0x1153E0` | 228 × 88 | Importance 280, sensitivity 244, receipt 241 and date fields 230/231 |

String tables 22 and 32 supply Low, Normal, High and the sensitivity labels. The two body fields share a rectangle. One has a horizontal scrollbar. The draft switch and reader use that distinction. The resources do not establish the runtime focus sequence, initialization, filing semantics or host delivery behavior.

The original templates specify 8-point Helv. The rebuild uses 8-point MS Sans Serif, centered modal windows, standard list boxes, local captions and sample data. The cabinet's list is inset to avoid clipping the bottom edge. The folder reader changes the return label and mnemonic so Alt+F still opens File It. Address details use a plain information box. Native Win16 custom drawing, small indicator controls, host-only fields and long-term storage remain open.

## WinCIM 2.0.1 preferences and terminal

These are absolute hexadecimal file offsets in the same English WINCIM.EXE identified above. Dimensions are dialog units. The Win32 resources in `src/client/wincim_preferences.rc` reproduce the control groups, order and geometry. Centering, host font substitution and disabled states can differ.

| Original resource | Offset | Size | Control evidence |
| --- | --- | --- | --- |
| GENERALPREFS | 110640 | 209 × 163 | 22 controls including initial desktop 401–402 and sort order 405–408 |
| SET_FUNCTION_KEYS | 10F980 | 194 × 188 | 35 controls including labels 220–229 and definitions 200–209. Named SETFUNCTIONKEYS in the rebuild. |
| SETFONTS | 110C80 | 120 × 84 | Seven categories 411–417 with Select and Defaults |
| TERMPREFS | 110BA0 | 130 × 60 | Buffer lines and Strip High Bit, 501–502 |
| TERMINAL_QUERY | 119E40 | 136 × 46 | Manual Connect checkbox and Connect, Cancel and Help |
| CHANGERIBBON | 119F20 | 281 × 128 | Ten 26 × 26 buttons 101–110, icon list 123, Browse 124, activity list 125 and Default 126 |
| TERMINALMENU | 10EC00 | Menu | File → Leave (Ctrl+L) and terminal-specific Special commands |
| String blocks 43 and 44 | 11DC60 and 11DD20 | Text | Activity labels and duplicate activity warning |
| String block 26 | 11C980 | Text | Unsent mail warnings |

The optional Win16 CIMICONS.DLL contains RT_ICON IDs 1–16. The 32 × 32 four-bit icons and masks start at 0x0F20 in 752-byte slots through 0x3B30. After validating the full file, the reader passes individual image data to CreateIconFromResourceEx. It never loads the DLL as code.

The WinCIM manual documents [the buffer and key definitions, printed pp. 80, 83–85](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=88), [General Preferences, pp. 132–133](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=140) and [ribbon assignment, p. 139](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=147). The manual describes an earlier edition. Use the release resources for exact labels and dimensions. The 15 activities, sample pages, input handling, font limits, defaults and profile storage in this reconstruction need comparison with a running 2.0.1 installation.

## WinCIM 2.0.1 Executive News

Absolute hexadecimal offsets in the English WINCIM.EXE identified above. Sizes are dialog units. The [rebuilt resources](../src/client/wincim_news.rc) use 8-point MS Sans Serif for the original 8-point Helv. The ENSMENU resource at 10E6E0 distinguishes the Stories menu from the regular Services menu. String blocks 12 and 13 at 11B360 and 11B520 include browse and search titles and the warning on leaving with marks.

| Dialog | Offset | Size |
| --- | --- | --- |
| ENSPREFS | 10FF20 | 190 × 69 |
| HEADLINENEWS | 117DA0 | 336 × 46 |
| SEARCHFOLDER | 112F00 | 278 × 113 |
| SELECTFOLDER | 113260 | 178 × 98 |
| STORYLIST | 1133C0 | 272 × 114 |
| STORYBOX | 113460 | 272 × 125 |
| FCSTORYBOX | 113560 | 260 × 127 |
| CLEARFOLDER | 113600 | 156 × 64 |
| MARKEDSTORIES | 1136E0 | 220 × 111 |
| PREVIEWBOX | 113860 | 256 × 91 |
| MARKEDPREVIEW | 113980 | 256 × 91 |

With a matching local executable the ribbon reader also decodes eight 768-byte icon resources. Entries 65–70 start at 12D0A0, 12D3A0, 12D6A0, 12D9A0, 12DCA0 and 12DFA0. Select Folder (51) and News Headline (98) start at 12A6A0 and 1333A0. The first toolbox assignment is inferred. The built-in buttons use project drawings.

The [earlier WinCIM manual](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=40) illustrates the vertical toolbox and describes browsing, searching and filing marked stories on printed pages 32–38. [News Preferences](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=145) describes the personal-folder deletion option. The manual informs behavior across releases. Toolbox spacing, sample content, local matching, headline cycling, window ownership and centering are reconstruction choices. The named resource test covers the eleven templates and the additional ENSTOOLS dialog. See the [offline exercise](GUI.md#executive-news) for the interaction checks.

## CompuServe 3.0.1 and 2000 artwork

The original PE resource directories identify these images. The reader accepts only the following complete files. Offsets are absolute byte positions. Addresses are preferred VAs from the image base and resource entry.

| Input | Bytes | SHA-256 |
| --- | ---: | --- |
| 3.0.1 WINCIMR.DLL | 3,469,824 | `67f35be17b5e8fb9add9497f20a9df90dea62d5013423e543459040196a9742a` |
| 2000 v5.0 resource.dll | 479,232 | `cfe375012a2103de524448a7de75d18b774860e6eea4f9da48b91e2556850677` |

| Module and resource | File offset | VA | Use |
| --- | ---: | --- | --- |
| WINCIMR.DLL IDLABEL | 1735772 | `0x122DB65C` | 99 × 22 Home Desktop label |
| WINCIMR.DLL IDSIDE0 through IDSIDE5 | 1990568 + 14676 × index | `0x123199A8` through `0x1232B84C` | Six 252 × 54 strips. The left 126 pixels show the resting state and the right 126 the pressed state. |
| WINCIMR.DLL SPLSH2 | 2941636 | `0x12401CC4` | 420 × 243 splash |
| resource.dll IDBSPLASH256 | 195464 | `0x1002FB88` | 414 × 214 splash |
| resource.dll RT_ICON 31 | 101416 | `0x10018C28` | 2,216-byte application icon |

For the four bitmap entries the first pixel follows the 40-byte header and 256 four-byte palette entries. The splash duration in the reconstruction is an approximation.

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
