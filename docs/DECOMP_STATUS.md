# What works

A matching export table says that a library has the right names and numbers. It says nothing about what happens behind them. This page keeps the two apart.

## Windows programs

| Program | Original | State |
| --- | --- | --- |
| `wincim.exe` | WinCIM 2.0.1, 1995 | **Signs on to a host, and mail works.** The rest is an offline sample behind the original's windows |
| `vidtex.exe` | VIDTEX 4.1, 1985 | Offline sample: a terminal with menus and an RLE picture |
| `cs3.exe` | CompuServe 3.0.1, 1996 | Offline sample: Home Desktop, Filing Cabinet, To-Do List, forum reader |
| `wcs2000.exe` | CompuServe 2000 5.0, 1999 | Offline sample: toolbars and channels. Has the 4 exports of the original |
| `gocserve.exe` | WinCIM, 1995 | Recreated from the original's code. Hands a service name to a running WinCIM |
| `cs.exe` | CompuServe 2000 5.0 | Recreated from the original's code. Starts `wcs2000.exe` |
| `k.exe` | CompuServe 3.0.1 | Recreated from the original's code. Repairs the `news:` entry in the registry |

The offline samples run against a small server inside the program. Nothing leaves the computer.

### WinCIM 2.0.1 on a host

| | State |
| --- | --- |
| Sign-on with password, reasons when it fails, Cancel, Disconnect | Works |
| Get New Mail, Search New Mail, Read, Reply, Forward, Delete | Works |
| Create Mail, Out-Basket, Send and Receive All Mail | Works. CC, blind copies, importance, sensitivity, release and expiration dates |
| Files with a message | One for each message, up to 4 MB together with the text. **More** in the reader saves it |
| Connection window | Works, without a baud rate |
| In-Basket, Out-Basket, Filing Cabinet | **In memory only.** They are empty again after a restart. Mail stays at the host until it is deleted in Get New Mail |
| Receipts | Only a label. No receipt is sent |
| Saved password, several sessions, modems | Not built. The controls are inactive |
| Send File, Address Book, Member Directory, InfoPlex | Not built. The commands are inactive or show samples |
| Forums, CB, news, quotes, weather, Explore on a host | Not built. They always show the offline sample |

**Passwords and mail travel unencrypted, as in 1995.** All of this was tested under Wine and [on Windows](GUI.md#windows-regression-results).

## Host and command line

| Program | State |
| --- | --- |
| `cis_server` | Members with hashed passwords and private mailboxes, in a directory. Sign-on, packets and mail follow WinCIM 2.0.1. Menus, forum, CB, quotes, weather and news are samples in layouts of this project |
| `cis_cli` | Signs on, reads, sends and deletes mail, shows the samples |

**No original program has been tried against the server.** The tests hold a conversation written down from WinCIM's code. See [the protocols](PROTOCOLS.md).

## Libraries

All 15 have the export table of the original: 135 of 135 names and numbers, plus 4 in `wcs2000.exe`. Behind the names:

| Library | Exports | State |
| --- | ---: | --- |
| `gtbn240c.dll` | 55 | **Partly.** Reads GIF, keeps a picture in memory, answers questions about it. JPEG and PNG report that they cannot be read. Indexed pixels, saved areas and clearing by index do nothing |
| `fcfold32.dll` | 10 | **In memory.** Folders can be added, found, renamed and deleted. It does not open `CABINET.DAT`, although `cis_core` can read and write that file |
| `csiras.dll` | 9 | **In memory.** Entries can be set, renamed and deleted. It never touches Windows' own dial-up entries |
| `dragman.dll` | 27 | **In memory.** Keeps the state of a drag. Not compared with the original's behavior |
| `csmedia2.dll` | 20 | Mostly a placeholder. Holds bytes and a sound format, recognizes WAV and MIDI, plays nothing |
| `formcb.dll`, `news.dll`, `termin.dll`, `dlgpp.dll`, `generl.dll` | 1 each | Placeholder. `Register` reports the name of the plug-in |
| `raschk32.dll`, `smmccta.dll` | 2 each | Placeholder with fixed answers |
| `csddial.dll`, `iwengx32.dll`, `sysres.dll` | 2, 2, 1 | Placeholder with fixed answers |

## Portable library

| Part | State | Checked by |
| --- | --- | --- |
| B+ packets (`cis_link`) | Complete for messages. No file transfer | Expected bytes, damaged and lost packets, fuzzer |
| Fields and packed text (`cis_hmi`, `cis_sixbit`) | Complete | Expected bytes, every character, fuzzer |
| Session and mail messages (`cis_start`, `cis_mail`) | Complete for what WinCIM uses | Expected bytes from `WINCIM.EXE`, fuzzer |
| Members and mailboxes (`Store`) | Complete | Restart, damaged files, limits |
| RLE and GIF, `CABINET.DAT`, `FAVORITE.DAT`, `QUOTES.DAT` | Complete for reading. GIF writing is minimal | Round trips, original files of WinCIM 2.0.1, fuzzer |
| `CONENCRYPT` | Complete, and used nowhere | Round trip |

## Original archives

`tools/verify_reference.py` knows the fingerprints of these seven. None of them is in the repository. [Details](ERAS_EVOLUTION.md).

1. `Vidtex_Copy.dsk`: VIDTEX 4.1 for the Apple II, 1985
2. `WINCIM-v1.4.zip`: WinCIM 1.4, 1995
3. `Compuserve_2.0.1.zip`: WinCIM 2.0.1, 1995
4. `NETLNCH.zip`: NetLauncher with SPRY AIR Mosaic, 1995
5. `CompuServe301and25.iso`: CompuServe 3.0.1, 1996, and WinCIM 2.5
6. `CompuServe2.6-Disk1.img`: the first of four disks of CompuServe 2.6, 1998. `WINCIM.EXE` is not on it
7. `SetupCS2000.exe`: CompuServe 2000 5.0, 1999
