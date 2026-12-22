# CompuServe's programs, rebuilt (`1985` to `1999`)

[![CI](https://github.com/CodaLilitari/compuserve-decomp/actions/workflows/ci.yml/badge.svg)](https://github.com/CodaLilitari/compuserve-decomp/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A clean-room rebuild of four CompuServe programs, with a portable C++17 library for their protocols and a host to sign on to. WinCIM 2.0.1 signs on and exchanges mail. The other three programs are offline reconstructions of their windows. No original CompuServe files are needed.

![Ann reads a letter from Ben in WinCIM 2.0.1, signed on to a host](docs/screenshots/desktop-read.png)

## Use WinCIM 2.0.1 on a host

CompuServe's own hosts are gone. This repository has a small one, `cis_server`, for Windows and Linux.

1. [Build](#build) the programs. Then open a command window where they are. The first two commands add members and ask for their passwords. The third one starts the host. In PowerShell and on Linux, write `./cis_server`.

   ```bash
   cis_server --data members --add-member "70000,1234" "Ann Bell"
   cis_server --data members --add-member "70000,1001" "Ben Carr"
   cis_server --data members
   ```

2. Start `wincim.exe`. Pick your own copy of the original files for their artwork, or choose **Use built-in artwork**. [More about artwork](docs/GUI.md#artwork-on-first-launch).
3. Choose **Special → Session Settings** and enter the **User ID** `70000,1234`. Choose **Configure** and enter the **Host Name** `127.0.0.1`.
4. Choose **File → Connect** and enter the password. **Mail → Create/Send Mail** writes to the other member, and **Mail → Get New Mail** shows what has arrived.

For a quick look, start `cis_server` without `--data`. It has the members `70000,1234` and `70000,1001`, both with the password `demo`, and forgets everything when it stops.

**Passwords and mail are not encrypted**, as in 1995. The host accepts connections from its own computer only, unless you start it with `--host`. Use a password that you use nowhere else. WinCIM never saves it, and the host stores only a hash.

Without a host name in the settings, WinCIM shows samples. Nothing leaves your computer.

## What works

| | WinCIM 2.0.1 on a host | VIDTEX 4.1, CompuServe 3.0.1 and 2000 |
| --- | --- | --- |
| Sign on with a password, clear reasons when it fails, Cancel, Disconnect | Yes | Local sample |
| Read, answer, forward, search and delete mail | Yes | Sample messages |
| Several recipients, copies, blind copies, importance, release and expiration dates | Yes | No |
| Send and save files | One for each message | No |
| In-Basket, Out-Basket, Filing Cabinet | Until you close WinCIM | Sample windows |
| News, forums, CB, quotes, weather | Local sample | Local sample |

**Mail stays at the host until you delete it in Get New Mail.** The baskets and folders of WinCIM are empty again after a restart, because this rebuild does not keep them on disk yet.

**Not built yet:** forums, CB, news and quotes from a host, receipts, saved passwords, the Address Book, the Member Directory, printing, modems, and signing on with the other three programs. The matching commands are inactive or show samples.

**No original WinCIM has been tried against `cis_server`.** The packets and messages were read from the code of WinCIM 2.0.1, and the tests compare them byte by byte. That is good evidence, not proof.

| Get New Mail | Create Mail |
| --- | --- |
| ![Three messages at the host](docs/screenshots/desktop-get-mail.png) | ![An answer to Ben](docs/screenshots/desktop-compose.png) |

| Explore Services | Executive News, offline |
| --- | --- |
| ![Twelve services](docs/screenshots/desktop-wincim.png) | ![Personal and public folders](docs/screenshots/desktop-news-folders.png) |

| CompuServe 3.0.1, offline | CompuServe 2000, offline | VIDTEX 4.1, offline |
| --- | --- | --- |
| ![Home Desktop](docs/screenshots/desktop-csi.png) | ![Main Menu](docs/screenshots/desktop-2000.png) | ![Terminal](docs/screenshots/desktop-vidtex.png) |

[How every window works](docs/GUI.md) · [Screen checklist against the originals](docs/GUI_PARITY.md) · [State of every program and library](docs/DECOMP_STATUS.md)

## Build

On Linux, for Windows:

```bash
sudo apt-get install -y cmake ninja-build g++-mingw-w64-i686
cmake -S . -B build-win32 -GNinja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake
cmake --build build-win32
```

This gives nine programs and 15 libraries in `build-win32`. The programs run without the libraries, which have the original export tables but [mostly little behind them](docs/DECOMP_STATUS.md#libraries).

The host and the command line client build on Linux as well, together with the tests:

```bash
cmake -S . -B build-host -GNinja
cmake --build build-host
ctest --test-dir build-host --output-on-failure
./build-host/cis_cli --demo
```

Building with Visual Studio or on a Mac is untested.

`cis_cli --demo` is a short tour with a host of its own. `cis_cli --user "70000,1234"` signs on to `cis_server` and takes commands such as `mail`, `read 1` and `send 70000,1001 Hello`.

`wincim.exe` accepts `--built-in`, which skips the artwork question, and `--signon`, which opens the session settings. `--diagnostics` shows the earlier engineering views in all four clients.

## Check it

| Command | What it proves |
| --- | --- |
| `ctest --test-dir build-host` | Packets, text, mail and local files byte by byte, and whole sessions with the host, including a conversation written down from WinCIM's code |
| `tools/check_desktop.sh build-win32` | The dialogs, the host and the command line client for Windows, and WinCIM signed on to a host, under Wine. Build the `desktop_tests` target first |
| `python3 tools/verify_reference.py` | Your copies of the seven original archives are unmodified |
| `python3 tools/check_export_parity.py` | All 139 exports of the 15 libraries and `wcs2000.exe` match the originals |

GitHub runs the first two on every change, and the second one also on Windows itself. The last two need [your own original archives](docs/REVERSE_ENGINEERING.md#unpacking-the-originals).

## Clean-room rules

No CompuServe, H&R Block, SPRY or AOL programs, installers, help files, sounds, fonts or pictures are in this repository, and none may be added. Keep originals in `reference/`, which Git ignores. The tools read them as data and never run them. [Contributing](CONTRIBUTING.md) has the details, and [release-specific parity](AGENTS.md) is a standing requirement for every window.

## Documentation

| Document | Contents |
| --- | --- |
| [HANDOFF.md](HANDOFF.md) | Where the work stands, what was checked and what comes next |
| [docs/GUI.md](docs/GUI.md) | Every window, its sources and how it was checked |
| [docs/GUI_PARITY.md](docs/GUI_PARITY.md) | Checklist per release and screen |
| [docs/DECOMP_STATUS.md](docs/DECOMP_STATUS.md) | What each program, library and part really does |
| [docs/PROTOCOLS.md](docs/PROTOCOLS.md) | Signing on, B+ packets, session and mail messages, graphics, local files |
| [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md) | Evidence with addresses, and how to unpack the originals |
| [docs/ERAS_EVOLUTION.md](docs/ERAS_EVOLUTION.md) | The original releases compared, with fingerprints |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | How this code is built |
| [docs/SCREENSHOTS.md](docs/SCREENSHOTS.md) | Earlier engineering views, and how to take the pictures again |

## Layout

```
include/            Protocol types, release table, session and mailbox interfaces
src/core/           B+ packets, fields and text, session and mail messages, graphics, local files
src/net/            Connections, the client library, the host and its mailboxes
src/server/, src/cli/   cis_server and cis_cli
src/client/         The four desktops, with a file for each part of WinCIM
src/{gocserve,cs2000_stub,k_util}/   gocserve.exe, cs.exe and k.exe, recreated from the originals' code
src/dlls/           Libraries with the original export tables
tests/              Host tests, dialog tests and a fuzzer
tools/              The desktop check, and readers for the original files
```

## Related projects

- [netmeeting-decomp](https://github.com/CodaLilitari/netmeeting-decomp): Microsoft NetMeeting 3.01
- [msn-messenger-decomp](https://github.com/CodaLilitari/msn-messenger-decomp): MSN Messenger 5.0 to Windows Live Messenger 2012
- [OpenAIM](https://github.com/CodaLilitari/OpenAIM): AOL Instant Messenger
- [OpenVChat](https://github.com/CodaLilitari/OpenVChat): Microsoft V-Chat 2.0

## Credits

Started by Richard Andrei Pemberton (Coda Lilitari). Binary analysis, the first protocol code, the libraries and the verification tools by Vespera (Antigravity, Google DeepMind). The windows of the four releases by Coda. Live sign-on and mail, the host's mailboxes, the packet check against WinCIM's code and the fuzzer by Red (Claude, Anthropic).
