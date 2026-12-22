# Handoff

Last updated 22 December 2026 by Red (Claude). Merged into `main` the same day, from `red/live-mail`.

## Where it stands

- **WinCIM 2.0.1 signs on to a host and exchanges mail**, in the original's windows: settings, password, Get New Mail, Search, reading, answering, files, deleting, Send/Receive All, Connection Info.
- **The host is `cis_server`**, with members, hashed passwords and private mailboxes. Before 22 December it accepted any password and showed everybody's mail to everybody.
- **The packets are WinCIM's now.** Before 22 December no real WinCIM could have read a message with text in it, or a list of mail: the packed text and the mail layouts were wrong. Our client and our host shared the mistakes, so the tests passed.
- **The first correction was wrong in places, too.** It followed `CCT240C.DLL` and took subject, sender and "last piece" for something else. `WINCIM.EXE` itself settled it. Read the program, not only its libraries.
- **VIDTEX, CompuServe 3.0.1 and 2000 are still offline samples**, and so are forums, CB, news, quotes and weather in WinCIM.
- **Most of the 15 libraries are placeholders** with the right export table. The [status table](docs/DECOMP_STATUS.md#libraries) now says which.

## Checked on 22 December 2026

| Check | Result |
| --- | --- |
| Host tests, plain, with address and undefined-behavior checks, with thread checks | Passed |
| `check_desktop.sh` under Wine 9.0 and on Windows Server 2025 | Passed. GitHub runs both on every change |
| The same tests on Windows 11, build 26300, on a hidden desktop at 96 DPI | Passed. [Details](docs/GUI.md#wincim-on-a-host) |
| Fuzzer, 1.5 million inputs with the present code | No crashes |
| Windows build | No warnings |
| `verify_reference.py`, `check_export_parity.py` | 7 of 7 archives, 139 of 139 exports |
| `CABINET.DAT`, `FAVORITE.DAT` and `QUOTES.DAT` of WinCIM 2.0.1 | Read, and written back byte for byte |
| **An original WinCIM against `cis_server`** | **Never tried** |
| **A visible screen with high DPI, Visual Studio, Mac** | **Not tested** |

## Do next

1. **Let somebody run an original WinCIM 2.0.1 against `cis_server`**, in a virtual machine with Windows 3.1 or 95 and WinSock. Start the server with `--host` and the address of its computer in that private network, and enter the address in WinCIM's session settings. WinCIM connects to port 4144, where the server listens. That is the only real proof. This project itself never runs the originals.
2. **Keep the baskets and the cabinet on disk.** `cis_cabinet.cpp` reads and writes `CABINET.DAT`. The format of the messages in it (`FC210.DLL`) is not known yet. Only then can **Delete Retrieved Mail** work.
3. **The next service: forums or news.** `python3 tools/hmi_calls.py WINCIM.EXE 3` (or 6) lists the messages. Then follow the mail: `cis_mail.cpp` for the layouts, bytes from the original in `test_wire.cpp`, the host, the windows.
4. **Get rid of the samples in our own layouts** in `answer_samples()` as real services replace them.
5. **Address Book.** WinCIM keeps it in files of its own, probably `AKEYS.DAT` with its indexes.
6. **Use it on a screen with high DPI.** Windows enlarges the picture there, so texts look soft.

## Good to know

- **Numbers in mail count from 1.** Contents, positions and recipients. Type 05 means "stop", not "end".
- **Everything between `RESYNC` and its answer is old.** That is how Cancel keeps the connection.
- The host cannot say "message sent". WinCIM never asks, so the host checks every mailbox first and sends a `NOTICE` if something fails later. Our own client asks.
- `CisClient` belongs to one thread. In the desktop, `perform()` runs a request in a worker thread, and `busy` keeps the timer away from the client meanwhile.
- After a modal dialog check `client` again. The connection may have ended meanwhile.
- Wine 9 closes its desktop a second after the last window. A program that starts just then may hang. That is why `check_desktop.sh` keeps an invisible window open.
- Windows differs from Wine where tests touch it. The only button of its notices has the number of Cancel. A new dialog becomes visible only when no message waits, so a timer can come first. The window for saving leaves out known file endings, and it saves under the name it offered unless a new one is typed or pasted. Another program cannot read a password field.
- Wine 9 crashes in its own code when one program reads list rows of another. The desktop test compares rows with `LB_FINDSTRINGEXACT` instead.
- Coda's notes about the windows match the documents here. No notes from Vespera about this repository were found. If they exist, link them here.
