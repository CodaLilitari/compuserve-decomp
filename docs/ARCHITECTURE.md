# How this code is built

![The programs, the library and what they use](screenshots/architecture-graph.png)

Portable C++17 without other libraries. The windows use plain Win32 and build with MinGW-w64 for 32-bit Windows.

## From a window to the wire

When you choose **Get New Mail**, the request passes these layers. Each one knows only the one below it.

| Layer | Files | What it does |
| --- | --- | --- |
| Windows | `src/client/wincim_session.inc`, `wincim_mail.inc` | Dialogs of WinCIM 2.0.1, baskets, one worker thread for a request |
| Session | `src/net/cis_client.cpp`, `cis_server.cpp` | Who speaks when: signing on, entering mail, requests, answers, Cancel |
| Messages | `src/core/cis_start.cpp`, `cis_mail.cpp` | The fields of each [message](PROTOCOLS.md#5-mail). Host and terminal use the same code |
| Fields and text | `src/core/cis_hmi.cpp`, `cis_sixbit.cpp` | Numbers, dates and packed text |
| Channel | `src/net/hmi_channel.cpp` | Joins the packets with a connection and a clock |
| Packets | `src/core/cis_link.cpp`, `cis_bplus.cpp` | B+: numbers, checks, quoting, windows, repeats |
| Connection | `src/net/stream.cpp` | TCP with WinSock or POSIX. Every wait has an end |

The packet layer has no socket and no clock. Bytes and the time go in, bytes and messages come out. So the tests can lose, damage and delay packets as they like.

`CisClient` belongs to one thread at a time. Only two calls may come from another thread: `cancel()` ends the connection, `interrupt()` ends the running request and keeps the connection.

## The host

`cis_server` has a thread for each connection, up to 64. It signs off whoever does nothing for 30 minutes. Mail follows the original's layouts. Menus, forum, CB, quotes, weather and news are samples in memory, in layouts of this project.

`Store` (`src/net/cis_store.cpp`) keeps members and mail, in memory or in the directory after `--data`:

```
members.txt             number, rounds, salt, hash and name of each member
mail/70000_1234/
    00001.txt           a message with its texts and files
    last                the highest number so far, so that no number comes twice
    visit               the time of the last visit
```

- A file is written under another name and then renamed. After a crash you have the old one or the new one.
- Damaged messages are left alone and named at the start.
- Passwords are stored as PBKDF2 with HMAC-SHA-256 and 60,000 rounds. A wrong number takes as long as a wrong password.
- Limits: 4 MB for a message, 1000 messages or 32 MB for a mailbox, 200 recipients.
- The server reads the directory when it starts. Restart it after `--add-member`.
- On Linux and macOS a new directory is readable by its owner only. On Windows it has the rights of the folder around it.

## The desktops

One source file, `src/client/multi_era_ui.cpp`, becomes four programs. `CIS_TARGET_ERA` chooses the release. `classic_ui.inc` has the windows of all four, and the `wincim_*.inc` files have what only WinCIM 2.0.1 needs: services, mail, news, preferences, terminal, session. The `.rc` files beside them hold the measured dialogs.

Each desktop starts a small `CisServer` of its own for the samples. It listens on the computer itself, on a port that the system chooses. WinCIM's connection to a real host is separate from that.

A request to the host runs in a worker thread behind the small transfer window. The window looks every 40 milliseconds whether it has ended. Otherwise the main window asks the host twice a second for news, so an announcement or a lost connection shows up without a click.

`gocserve.exe`, `cs.exe` and `k.exe` are small helpers recreated from the code of the originals. The [15 libraries](DECOMP_STATUS.md#libraries) have the export tables of the originals, and most of them little else. `cs3.exe` and `wcs2000.exe` load some of them if they are there, mainly for the [engineering views](SCREENSHOTS.md). No window depends on them.

## Reading data from others

A host, another member or a file on disk may send anything. The readers in `cis_core` check every length, stop at the first field that does not fit, and never go on with half a message. `tests/fuzz_cis.cpp` feeds them arbitrary bytes. What it can read it writes again, and both must agree. New readers belong there, too.
