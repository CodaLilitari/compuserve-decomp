# Using the CompuServe desktop clients

Start any client with no arguments. WinCIM 2.0.1 can [sign on to a host](#signing-on) and exchange mail there. Everything else comes from a small sample service inside the program: the names, messages, quotes and stories are made up, and nothing leaves your computer. CompuServe's own hosts no longer exist.

## Artwork on first launch

![Choose any combination of the three WinCIM files](screenshots/desktop-setup.png)

On the first launch of each graphical client, click **Browse** for a file from your original installation or disk, then **Use selected artwork**. You can also paste a full path. Keep these files in a separate folder on a local drive. No original program is started. The client checks the exact file size and SHA-256 before reading images into memory.

| Version | Files to select | What changes |
| --- | --- | --- |
| WinCIM 2.0.1 | Disk 2 `EXPLORE.LIB`, installed `WINCIM.EXE` and optional `CIMICONS.DLL` in any combination | The archive provides the banner and twelve Explore tiles. The executable provides ribbon, title and news icons. The library adds 16 choices to Customize Ribbon. |
| CompuServe 3.0.1 | `WINCIMR.DLL` | Startup picture, Home Desktop label and six two-state sidebar buttons |
| CompuServe 2000 v5.0 | `resource.dll` | Startup picture and application icon |
| VIDTEX 4.1 | No file needed | The terminal and RLE page have no optional artwork prompt. |

Choose **Use built-in artwork** to continue without originals. **Decide later** or Esc does this for one session. **Remember my choice on this PC** stores only the selected paths or a built-in preference in the current Windows profile under `HKCU\Software\CodaLilitari\ClassicClients\Artwork`. Each release has a separate setting. If a saved file changes or disappears the client asks again. In **Help → Artwork**, confirm a new choice for the next launch, choose **Reset and ask on next launch** to forget the saved choice or cancel to leave it untouched.

For testing, `--built-in` ignores preferences and explicit paths for one launch. `WINCIM_EXPLORE_LIB`, `WINCIM_ICON_SOURCE` and `WINCIM_ICON_LIBRARY`, `CS3_RESOURCE_FILE` or `CS2000_RESOURCE_FILE` override the saved selection. With these set, `--check-artwork` checks the expected inputs without an interactive window or service. The WinCIM test requires EXPLORE.LIB and WINCIM.EXE and checks the optional icon library if supplied. Previously saved two-file choices still work. See the [resource tables](REVERSE_ENGINEERING.md#local-wincim-201-artwork). Keep the original files and any images displaying them out of commits.

## WinCIM 2.0.1

![Illustrated ribbon and twelve Explore Services buttons](screenshots/desktop-wincim.png)

The Explore Services window is a native MDI child. Move it aside, select a service, or use the Window menu to arrange multiple children. Try **News & Weather**, select a story and then select Weather. Use **Ctrl+G**, type **MAIL** and press Enter. **Ctrl+F** opens the Filing Cabinet. Double-click a folder that has local content. **Esc** closes the active child. The real Go message, command-line targets such as `+CIS:MAIL` and the interactive dialog use the same destination catalog.

The [WinCIM manual](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=20) describes the ribbon on printed page 12, Go on page 26 and session settings on pages 73–74. The [2.0.1 screenshot on slide 66](https://2023.apricot.net/assets/files/APPS314/satellitebroadbandfo_1677547360.pdf#page=66) shows the Explore window and toolbar. The version-specific menu and resource tables and the twelve sections in the local 2.0.1 media resolve differences between the editions.

### Signing on

You need a host. [Start `cis_server`](../README.md#use-wincim-201-on-a-host) on your own computer, or on another one in a network that you trust. **Passwords and mail travel unencrypted, as in 1995.**

1. Open **Special → Session Settings**, or start with `--signon`. Enter your **Name** and the **User ID** from the operator of the host. You can leave the password empty.
2. Choose **Configure** and enter the **Host Name**, for example `127.0.0.1` or `mycomputer:4144`. The port is 4144 unless you name another one. **Host IP Address** replaces the name if you fill it in.
3. Choose **File → Connect** and enter the password. **Cancel** stops the attempt. Commands that need the host, such as **Mail → Get New Mail**, connect by themselves.
4. The status bar shows **Connected** and your User ID. **Special → Connection Info** has the time of your visit before this one, the connect time and the last alert of the host. **Reset** and **OK** begin a new count.
5. **Ctrl+D** or **File → Disconnect** signs off. An alert says so when the host closes down or the connection breaks.

| Session settings | The host |
| --- | --- |
| ![Name and User ID](screenshots/desktop-settings.png) | ![WinSock Settings](screenshots/desktop-winsock.png) |
| **Password** | **Connection Info** |
| ![Password prompt](screenshots/desktop-password.png) | ![Last access and connect time](screenshots/desktop-connection.png) |

The password stays in memory until you close WinCIM and is never saved. The other settings and the connect time are stored in the same Windows profile key as Favorite Places. There is one session. **New**, **More**, **Modem**, **LAN**, the telephone number and everything else about modems is inactive. A line without a modem has no baud rate, so Connection Info shows `<Unknown>` there, as the original does for an empty value.

### Services and Favorite Places

| Services menu | Go |
| --- | --- |
| ![Services in the original menu order](screenshots/desktop-menu.png) | ![Go dialog with Service field](screenshots/desktop-go.png) |
| **Search Results** | **Favorite Places** |
| ![Find news and manage favorites](screenshots/desktop-results.png) | ![Favorite Places and editing buttons](screenshots/desktop-places.png) |

- Press **Ctrl+G**, type `MAIL`, then press Enter. An unknown keyword opens **Go Failure**. Correct the name there or choose **Find** to search the local directory. Help explains the local commands.
- Open **Services → Find**, enter `news` and press Enter. Double-click a result or use **Go**. **Add** saves a result in the right column. **Remove** asks for confirmation and leaves the service itself available.
- In **Services → Favorite Places**, add a description and a local service keyword, such as `WEATHER`. Use **Change** to rename the entry or change the destination. Opening it with **Go** counts an access. **Delete** removes the selected favorite after confirmation.
- The list and counts persist in the Windows user's `HKCU\Software\CodaLilitari\ClassicClients\WinCIM-2.0.1` key. The initial entries come from the sample service. The client leaves original data files alone. This preview supports 256 favorites and uses the system character set.
- **Ctrl+T** switches the service detail panes between fixed and proportional text. **Window → Arrange Icons** arranges minimized child windows. Unavailable commands are dimmed. Use `FORUMS` or `GRAPHICS` in Go to open those local services.

The [resource measurements](REVERSE_ENGINEERING.md#wincim-201-services) establish relative positions, order and dimensions. Dialog centering, help wording, validation, access counts, search results and favorite storage are local implementation choices. The directory searches titles and keywords in the sample catalog. It cannot search the historical host.

### Mail and Filing Cabinet

Without a connection these windows show samples, and nothing is sent. After **File → Connect** they hold your own mail. **Baskets, drafts, folders and mail preferences last only until you close WinCIM.** Your mail stays at the host until you delete it in Get New Mail.

#### Mail on a host

1. **Mail → Get New Mail** lists your mailbox. **Get** opens a message and copies it to the In-Basket. **Get All** copies everything. **Delete** marks a message and **Undelete** takes the mark back. The marked messages leave the host when you close the window and confirm.
2. **Mail → Search New Mail** shows only the messages for which everything holds that you fill in. **From** finds a part of a name or User ID.
3. **Reply**, **Forward** and **Mail → Create/Send Mail** open the editor. Choose recipients under **Address**: **TO**, **CC**, or **BC** for a blind copy. **Send Now** sends at once. If the host does not know a recipient, it sends nothing. WinCIM names the recipient and leaves your message open.
4. **Out-Basket** keeps a message for later. Send it from **Mail → Out-Basket** with **Send** or **Send All**. **Mail → Send/Receive All Mail** sends everything there and copies new mail to the In-Basket.
5. **Attach** adds one file and reads it at that moment. Text and file can have 4 MB together. A received file is named below the text. **More** offers to save it, and you choose where.
6. **Options** sets importance, sensitivity, and the days between which the host shows the message. Type dates in the order that Windows uses. **Receipt** is only a label, because the host sends no receipts. The small boxes beside **Attach** and **Options** show that something is set there.
7. **Cancel** in the small transfer window stops a long transfer. The connection stays.

| Get New Mail | Read Mail with a file |
| --- | --- |
| ![Three messages at the host](screenshots/desktop-get-mail.png) | ![A letter with a file](screenshots/desktop-read.png) |
| **Create Mail** | **File Attachment** |
| ![An answer](screenshots/desktop-compose.png) | ![A GIF with a description](screenshots/desktop-attach.png) |
| **Recipient List** | **Message Options** |
| ![One recipient and one copy](screenshots/desktop-recipient.png) | ![Expiration date](screenshots/desktop-options.png) |
| **In-Basket** | **Out-Basket** |
| ![Copies on this computer](screenshots/desktop-inbox.png) | ![One message to send](screenshots/desktop-outbox.png) |
| **Search New Mail** | |
| ![Search by sender and subject](screenshots/desktop-search.png) | |

What differs from the original:

- WinCIM kept its baskets and cabinet on disk and could delete mail from the host as soon as it was fetched. Here **Delete Retrieved Mail** stays inactive, because the copies are gone when the program closes.
- It stored received files in its download directory by itself. Here nothing reaches your disk without a question, and a file name from somebody else is only a suggestion.
- It asked whether to pay a surcharge. This one declines, and `cis_server` never has one.
- **Send File**, the search in the address book and the **From** button of Search New Mail are inactive. The address book lists the senders of the messages at hand.

#### Folders and drafts

This works with and without a host.

1. Double-click a message under **Mail → In-Basket**, or press **Ctrl+G** and enter `MAIL`. **Reply** starts a draft for the sender, **Forward** copies the text into a new one. In the editor, compare **Reformattable**, which wraps, with **Send as shown**, which scrolls sideways.
2. **Out-Basket** keeps the draft. Reopen it under **Mail → Out-Basket**. Saving it again changes the same draft.
3. In the editor, use **File It → New** to create a folder, then **Save** to file a copy. Press **Ctrl+F** on the desktop, resize the cabinet and rename the folder with **Change**. **File It** in the reader offers **Copy** and **Move**. Only empty folders can be removed.
4. In **Special → Preferences → Mail**, turn on **File Outgoing Messages** and enter the name of a folder. From then on a copy of each message goes there when you send it or put it into the Out-Basket, unless you clear **Auto-file** on that message.

| File It | Add New Folder |
| --- | --- |
| ![File It](screenshots/desktop-file.png) | ![Add New Folder](screenshots/desktop-new-folder.png) |
| ![Filing Cabinet](screenshots/desktop-cabinet.png) | ![Change Folder](screenshots/desktop-change-folder.png) |
| ![Filed messages](screenshots/desktop-folder.png) | ![Filed draft](screenshots/desktop-filed.png) |
| ![Store Message](screenshots/desktop-store.png) | ![Mail Preferences](screenshots/desktop-mail-prefs.png) |

The [dialog measurements](REVERSE_ENGINEERING.md#wincim-201-mail-and-filing-cabinet), the [session evidence](REVERSE_ENGINEERING.md#wincim-201-sessions) and the [release checklist](GUI_PARITY.md) say what was measured and what was chosen here. The controls use 8-point MS Sans Serif with the fonts of the computer. All pictures show the rebuilt x86 client with `--built-in` on a 960 × 640 screen at 96 DPI. The ones of signing on and of mail on a host come from Wine 9 in December 2026, the others from Wine 10, before the client could sign on. Their status bar still says "Local connection".

### Desktop preferences and Terminal Emulation

Start `wincim.exe --built-in` and open **Special → Preferences** (Alt+P, P). The artwork switch leaves your other desktop preferences in effect.

1. Under **General**, choose **Alphabetic**, confirm with **OK** and open **Services → Favorite Places**. Try **Accesses**, **Last Accessed** or **None** to change the order without rewriting your list. The preview tracks visits by keyword. Check **Favorite Places** and **Keep Window Maximized** and restart to see both changes.
2. In **General → Set Function Keys**, enter `Weather` and `GO WEATHER^M` beside Alt+1. Type the caret and the M. Confirm both dialogs. The label and definition last for this session. **Set Fonts** opens the screen font categories. Choose a category and **Select** to open the system font dialog. Use **Defaults** to restore the preview fonts.
3. In **Preferences → Ribbon**, select an icon and an activity, then click one of the ten buttons at the top. Try assigning Terminal Emulation to the first button. The same picture can appear twice. A second copy of an activity triggers a warning. Use **Default** to undo custom assignments and **OK** to apply. **Browse** here reads a matching `CIMICONS.DLL` for the session. Choose it under **Help → Artwork** to have it available on future launches. If the library is absent the slot uses its standard icon.
4. **Special → Terminal Emulation → Connect** opens the sample TOP menu. You can also press Ctrl+G and enter `ASCII`. Press Alt+1 for Weather, enter a menu number at TOP, or type `GO HMI` and press Enter to return to Explore. Ctrl+L closes the terminal. Everything runs locally.
5. In **Preferences → Terminal Emulation**, set **Number of Buffer Lines** to 3. Reopen the terminal and choose **Special → View Buffer**. The editable buffer retains the last three lines. Try **Clear Buffer** and **View Terminal**. Restore the preview default of 200 when done.
6. With **Prompt for Unsent Msgs** enabled, put a draft in the Out-Basket and close WinCIM. **No** keeps the preview open. Exiting discards the session's drafts.

| Desktop controls | Running examples |
| --- | --- |
| ![Special menu](screenshots/desktop-preferences.png) | ![General Preferences](screenshots/desktop-general.png) |
| ![Function Key Settings](screenshots/desktop-keys.png) | ![Fonts](screenshots/desktop-fonts.png) |
| ![Alphabetical Favorite Places](screenshots/desktop-sorted.png) | ![Initial Desktop](screenshots/desktop-startup.png) |
| ![Customize Ribbon](screenshots/desktop-ribbon.png) | ![Duplicate activity](screenshots/desktop-duplicate.png) |
| ![Terminal Preferences](screenshots/desktop-terminal-prefs.png) | ![Terminal Emulation](screenshots/desktop-terminal-query.png) |
| ![Weather from Alt+1](screenshots/desktop-terminal.png) | ![Terminal commands](screenshots/desktop-terminal-menu.png) |
| ![Three-line buffer](screenshots/desktop-buffer.png) | ![Unsent Messages](screenshots/desktop-unsent.png) |
| ![12-point terminal text after a corner drag](screenshots/desktop-terminal-resized.png) | ![Double-click on the mode bar](screenshots/desktop-terminal-mode.png) |

Desktop options, screen fonts, terminal settings and ribbon assignments use the **Desktop v1** value under the same Windows profile key as Favorite Places. Key definitions accept labels of up to eight characters and text up to 80 characters. Only a trailing `^M` submits a command. Use sample text. There is no modem, host session, script interpreter, printer or file capture. Some controls are disabled. See the [measurements and manual references](REVERSE_ENGINEERING.md#wincim-201-preferences-and-terminal) for differences from the original.

### Executive News

WinCIM 2.0.1 has two news commands. **Services → News Headline** opens a small window over Explore. Choose **More** for the second example and **Cancel** to return. **Ctrl+E** opens the separate Executive News desktop. The dollar sign in the menu belongs to the historical label. This preview uses local examples without a subscription, charges or a live connection.

| Special → Preferences → News | Services → News Headline |
| --- | --- |
| ![Four session options](screenshots/desktop-news-prefs.png) | ![Headline above the status bar](screenshots/desktop-news-headline.png) |
| ![Personal and public folders, with the toolbox on the left](screenshots/desktop-news-folders.png) | ![Stories menu before marking](screenshots/desktop-news-menu.png) |

#### Find and read a story

Choose **COMPUTING → Search**, type `GIF` in Search Terms and leave Story Headline selected. The result is the graphics story. In Public, choose **News by Company Ticker** and search for `CIS` for the other example. **Current News** filters by wire. Choose **None**, select the first wire with Space, then choose **Search**. Clear is available only for the personal folder. Cancel to keep the examples.

| Personal headline search | Company ticker |
| --- | --- |
| ![Search for GIF in COMPUTING](screenshots/desktop-news-search.png) | ![CIS in the ticker field](screenshots/desktop-news-ticker.png) |
| ![Current News with one wire selected](screenshots/desktop-news-wires.png) | ![Cutoff date and clear all options](screenshots/desktop-news-clear.png) |

1. Choose **COMPUTING → Browse**. Press Space on the first row. Selection and marking are independent.
2. Choose **Preview → Get → Next**. Esc returns to the list with the second row selected and the first still marked. Press Esc again to close the list.
3. Open **Stories → Retrieve Marked Stories**. Preview the first item, press Esc, then choose **Get All**. The session Filing Cabinet receives a copy in COMPUTING. The Delete Retrieved Stories preference applies to the personal folder only.
4. Press **Ctrl+L** to leave, then **Ctrl+F** for the Filing Cabinet. Select **COMPUTING** and press Enter twice. The saved story uses its own reader.

| Browse | Preview |
| --- | --- |
| ![Two sample headlines](screenshots/desktop-news-list.png) | ![Lead and destination](screenshots/desktop-news-preview.png) |
| ![Reading the first story](screenshots/desktop-news-read.png) | ![First story still marked after Next](screenshots/desktop-news-marked-list.png) |
| ![List for retrieval](screenshots/desktop-news-retrieve.png) | ![Preview with Unmark](screenshots/desktop-news-marked-preview.png) |

![Reopened news item in the Filing Cabinet](screenshots/desktop-news-filed.png)

The walkthrough and images use the rebuilt x86 `wincim.exe --built-in` on Wine 10, Xvfb, 960 × 640 at 96 DPI. Keyboard checks covered More, Ctrl+E, Browse, Space, Preview, Get, Next, Esc, marked retrieval, leaving and reopening the copy. Mouse checks selected folders and opened Search and Clear. The three searches above each returned one story. Clear was cancelled. Notices and creating, editing or deleting news folders remain disabled. The stories, dates, times, ticker tags and wire assignments are examples. See the [resource measurements](REVERSE_ENGINEERING.md#wincim-201-executive-news) for the historical basis and limits.

## The other desktops

| Program | Operation | Preview |
| --- | --- | --- |
| `vidtex.exe` | Type a menu number, `GO QUOTES`, `RLE`, `TOP` or `BYE`. The downloaded 256 × 192 graphic occupies a separate page. The terminal emulates the service interaction inside a Windows frame. | ![Text menu](screenshots/desktop-vidtex.png) |
| `cs3.exe` | Switch between Filing Cabinet and To-Do List. The Home Desktop sidebar provides Main Menu, Go, Find, Mail Center, My Information and Learn About. Use `--forums` for the local message reader. | ![CSi desktop](screenshots/desktop-csi.png) |
| `wcs2000.exe` | Use the two-row toolbar and channel directory. Select a channel to read its summary, then double-click to open it. Enter a service keyword in the Go field. | ![CompuServe 2000 desktop](screenshots/desktop-2000.png) |

The [February 1997 PC World review, printed page 92](https://vintageapple.org/pcworld/pdf/PC_World_9702_February_1997.pdf#page=100) and the local CS3.CNT help index document the Home Desktop. The [March 1999 advertisement](https://vintageapple.org/pcworld/pdf/PC_World_9903_March_1999.pdf#page=30) shows the two toolbar rows and a channel page. It predates the specific 5.0 service build. The [1986 service account](https://www.atarimagazines.com/v5n4/GoingOnline.html) describes the TOP prompt. These three layouts are approximations.

## Limits and checks

Some menus, typography, dialogs and content remain incomplete. Host window chrome and fonts vary. Geometry targets 96 DPI. Several categories share the small set of local services. Internet, Sports and Shopping report unavailable content. Printing is unavailable. Only WinCIM signs on to a host, and only for mail. The other desktops have no mail editor. There is no web browsing and no completed offline task processor. The earlier engineering presentations are available with `--diagnostics`, including `--diagnostics --signon` and `--diagnostics --forums`.

The portable service catalog test covers category order, aliases and invalid input. Under Wine 10 on an isolated 960 × 640 display, tests opened News & Weather by mouse, used Ctrl+G and MAIL, opened the cabinet, inspected session settings, selected the CSi Mail Center, and displayed the VIDTEX RLE page. WinCIM loaded the local ribbon and tiles and rejected a same-sized mismatched archive. The UI captures shown here use the built-in drawings. The first-run test rejected an altered archive. Reopening Help allowed the two WinCIM paths to be saved and reused, then replaced with built-in artwork. Direct file entry also loaded the 3.0.1 sidebar and 2000 icon. See the [Windows regression results](#windows-regression-results) for native coverage.

A separate isolated Wine 10 run at 960 × 640 exercised all seven Services dialogs. A bad service name went to Go Failure, then to Find and Search Results. A new Weather favorite was renamed and opened. After restart its saved title and one access were visible in Change. Confirmed deletion, adding and removing a search result, and opening MAIL and PLACES through Go also worked.

### WinCIM mail regression tests

`tools/check_desktop.sh build-win32` runs all desktop tests. Build the `desktop_tests` target first. On Linux it uses Wine with a private screen and a private profile. In Git Bash on Windows it opens many windows and changes WinCIM's settings, so it starts only with `CI=true`. Use a virtual machine for that. GitHub runs it both ways on every change. For mail it has two parts:

- **`test_wincim_mail.exe`** drives the real dialogs without a host: a long draft, recipients, a cancelled option change, release and expiration dates, attached files with difficult names, a new folder while filing, copy, move and auto-filing with an exception for one draft.
- **`live_wincim.exe`** starts a host of its own and the real `wincim.exe`, and works in its windows as a user would: session settings, a wrong and a right password, reading and answering with a file, deleting, Connection Info, a recipient that nobody knows, search, cancelling a long transfer, Send/Receive All, Ctrl+D and Esc, a host that closes down, and a restart. It checks at the host what has arrived there.

The script also runs `cis_server.exe` and `cis_cli.exe` and passes a letter with accents from one member to another.

An earlier run of the client on Wine 10 used the menu keys, the mouse on the ribbon and the Forward button, Enter, Esc, Ctrl+F and a drag at the corner of the cabinet. The draft kept two recipients and both lines when reopened.

### WinCIM preferences regression test

Build the optional Win32 target `test_wincim_preferences` and run `test_wincim_preferences.exe`. It checks the named resources, invalid settings, duplicate activities, image fallback and fixed ribbon commands. Run `test_art_setup.exe` for compatibility with earlier two-file choices.

The x86 rebuild ran on Wine 10 in an isolated 960 × 640 Xvfb desktop at a 96 DPI target. Menu accelerators, Tab and Enter opened the options and assigned Alt+1. The system font dialog opened and cancelled. Another run selected a 12-point terminal font and dragged the lower-right corner inward. Clicking Weather still submitted the assigned command. Double-clicking the mode bar switched to the editable buffer. Long lines scroll horizontally. Mouse assignment changed the first ribbon button to open Terminal Emulation, and Default restored the original sequence. Tests exercised the duplicate warning, alphabetical display, startup after restart, the Weather key, buffer limits, clearing, Ctrl+L, GO HMI and the exit prompt. A separate run drove Help → Artwork by entering just the library path and counted the icon list in the running dialog across three launches. Built-in, saved library and restored built-in showed 10, 26 and 10 choices respectively. The public images use the built-in drawings only. The full desktop interactions, font metrics and high DPI still need native verification.

### Artwork setup regression test

Build the optional Win32 target `test_art_setup` and run `test_art_setup.exe` on an isolated desktop. It uses a temporary test preference and a simulated source to exercise the real dialog, including deferred setup, one-session use, mismatch handling, saved choices, default focus, cancellation, missing files and reset. It does not open the system picker or verify original image decoding.

## Windows regression results

### WinCIM on a host

Checked on 22 December 2026 with built-in artwork.

| | Windows 11 Pro, build 26300 | Windows Server 2025 at GitHub |
| --- | --- | --- |
| Desktop | Hidden, 1280 × 720, 96 DPI | The visible one |
| Keys | Messages to the window | Real key presses |
| `test_art_setup`, `test_wincim_mail`, `test_wincim_preferences` | Passed | Passed |
| `live_wincim`, the whole session described above | Passed four times | Passed, now with every change |
| `cis_server` and `cis_cli`, a letter with accents | Passed | Passed |
| Accents typed into `cis_cli`, code pages 437, 850, 1252 and 65001 | Passed, and the password stays hidden | Not run |

On Windows 11 pictures were taken of 13 windows of a session and of the main windows of all four programs. They showed one mistake, now corrected: Explore Services said "Tools _Events" instead of "Tools & Events". All texts fit their controls with the fonts of Windows.

**Still open:** a visible screen with high DPI, a person with mouse and keyboard, and a running original beside it. The programs do not announce support for high DPI, so Windows draws them at 96 DPI and enlarges the picture.

### Earlier tests without a host

The MinGW-w64 x86 tests passed on isolated desktops in Windows 11 Pro build 26300 and Wine 10. Windows reported 96 logical DPI. Run the optional `test_art_setup` target's executable there to check the per-user dialog with simulated files. On Windows the original test binary returned error 740 before launch. Its new MinGW manifest requests the caller's existing privileges (`asInvoker`), and the test passed without elevation.

**WinCIM 2.0.1**

The WinCIM mail fixture created and reopened a draft, applied message options and exercised filing, copying, moving and mail preferences. The preferences fixture checked that named templates resolve, including the twelve news resources, rejected invalid settings and verified ribbon commands, duplicate detection and fallback icons. It does not drive the live preferences windows. The terminal, ribbon and Executive News interaction walkthroughs are from Wine.

Build and run `test_wincim_mail.exe` and `test_wincim_preferences.exe` in addition to the artwork test. The release-specific clients also passed the separate noninteractive artwork checks using matching local files.

These checks drive controls with window messages. The gallery still shows Wine.
