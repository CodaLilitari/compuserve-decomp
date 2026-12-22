# CompuServe desktop parity checklist

[Windows regression results](GUI.md#windows-regression-results) cover the artwork dialog, the WinCIM 2.0.1 dialogs, and signing on and mail on a host, on Windows 11 and Windows Server 2025. The screenshots use Wine 9 and 10. High DPI and the comparison with a running original are still open.

This is a working inventory of all windows. Each entry describes the specific evidence available. None of the clients is fully matched. See the [running previews and reproduction steps](GUI.md) and [resource measurements](REVERSE_ENGINEERING.md). All published captures use built-in artwork.

## Common first launch

The three graphical clients support native file selection or direct path entry, built-in images, one-session deferral and per-release choices. Help → Artwork supports changes and reset. The dialog regression fixture exercises deferred, cancelled, remembered, missing, mismatched and reset states. The matching-file readers have also run noninteractively on Windows. Recheck the real file chooser, lost file recovery and keyboard order on native Windows. Keep original images and captures containing them private.

## WinCIM 2.0.1 · English

| Screen | Verified reconstruction | Remaining work |
| --- | --- | --- |
| Main frame and Explore Services | Ribbon sequence, four-column MDI child, local tile and icon decoding. Mouse navigation, Go and cabinet shortcuts exercised. | Check window arrangement, button hints, inactive and pressed states against a running original. |
| Go and Go Failure | Sample keywords and recovery from a bad entry through Find. | Compare status text, help, centering and default focus. |
| Find, Search Results, Favorite Places, Add and Change | Local results, removal, access counts, rename and restart. | Exact result drawing and server-backed search remain open. |
| Session Settings, WinSock Settings, password prompt, connection progress | Measured dialogs that sign on to a host. Tested a wrong User ID, a bad port, a wrong and the right password, a host that is gone, and a restart that keeps the settings and forgets the password. | More than one session, the More, Modem and LAN pages, alternate sessions, saved passwords. Compare wording and focus with a running original. |
| Connection Info | Measured dialog with last access, port, session name, accumulated time since a date, Reset and last host alert, shown as `WINCIM.EXE` fills them in. | The original counts time in its INI file and per session. Compare rounding and the state without a connection. |
| Get New Mail, Search New Mail, Send and Receive All Mail, transfer progress | Measured dialogs on a host. Get, Get All, Delete, Undelete, deletion when the window closes, search by sender and subject, Cancel in the middle of a transfer without losing the connection. The library's tests cover the other search fields. | The From button and address search. Compare columns, sorting, the state after Get and the texts in the progress window. |
| In-Basket, Out-Basket and folder list | Measured list and action rows. Open, Enter, double-click, empty lists and draft editing. Send and Send All on a host. | Keep the baskets on disk, as the original did. Compare original columns, unread marks, sorting, keyboard deletion and long titles. |
| Read Mail | Measured header and two body styles. Reply with importance, sensitivity and a link to the message, forward with its file, file, expiration date, review of stored options. | More and sender details use simple local dialogs, and More saves a file after a question. The original stores files by itself and lists them. Check message navigation, address controls and font selection. |
| Create Mail and File Attachment | New, reply and forwarded drafts. Text retained across format changes and reopening. Send Now, one attached file with type and description, and the two indicator boxes. A recipient that the host does not know holds up the message, as in the original. | Check undo, long-line limits, exact wrapping, the indicator boxes and the file types offered. |
| Recipient List and Message Options | Add a recipient as TO, CC or BC, select importance and sensitivity, set receipt, release and expiration dates in the order of Windows, cancel changes. The library's tests check that blind copies stay hidden from the other readers. | Full address book, search, other address types. Receipts are only a label. Compare the check of dates. |
| Filing Cabinet, New and Change Folder | Resized by corner drag. Added, renamed and reopened a folder. | Verify minimized layout, original directory display, folder search, deletion and long-term storage. |
| File It and Store Message | File from a draft, copy from a reader, move to another folder and verify both lists. | Check same-folder copy, overwrite policy and offline database compatibility. |
| Mail Preferences | Original seven controls. Session-only auto-file and per-message opt-out tested, also for messages that are sent at once. | Verify defaults and exact filing time. Delete Retrieved Mail stays disabled until the In-Basket is kept on disk. |
| General Preferences and exit prompt | Measured dialog. Tested alphabetical display, maximized startup with Favorite Places after restart and both replies to the unsent mail prompt. | Check other sort orders, original defaults, hover timing, sounds, graphic menus, location and directories. |
| Fonts and Function Key Settings | Measured role and key controls. Cancelled the chooser, then applied a 12-point terminal font in another run. Assigned Alt+1 to a sample command. | Verify font application across all controls, printer roles, key persistence and additional control sequences. |
| Customize Ribbon | Changed a button by mouse, tested the duplicate warning, restored defaults. Verified 16 extra icons after selecting the matching library and restarting. | Compare all activities, ordering, icon spacing and keyboard focus. Test Browse in the original and rebuilt ribbon dialogs. |
| Terminal Preferences, Terminal Emulation and View Buffer | Observed the prompt, menu change, three-line limit, clearing, Alt+1, GO HMI and Ctrl+L. Resized by mouse and switched modes by double-click. | Compare original terminal chrome, echo, scrollback, selection, resize, character handling and file capture. |
| News Headline and News Preferences | Opened both templates, cycled headlines with More, then returned to Explore. | Check startup defaults, minimization, settings persistence and timing. |
| Executive News desktop and folders | Ctrl+E, toolbox and Stories menu. Tested personal, public wire and ticker searches. Opened Clear and cancelled. | Restore Notices and folder maintenance. Check clearing, resizing, service queries and original window stacking. |
| Stories, previews and cabinet copies | Marked a row, previewed, opened Next, returned with Esc, previewed the marked item and used Get All. Reopened the copy through Ctrl+F. | Compare the original list drawing, multiple marked folders, deletion, automatic removal and session storage. |
| Forums and CB Preferences | Disabled menu entries. | Restore each release-specific dialog and its local behavior. |
| Weather, Quotes, Forums, CB, Graphics and remaining services | Local catalog and sample detail views with selected links. | Restore dedicated windows, service menus, keyboard navigation and resize behavior separately. |

See the [Executive News walkthrough](GUI.md#executive-news), [preferences and terminal walkthrough](GUI.md#desktop-preferences-and-terminal-emulation) and [test results](GUI.md#wincim-preferences-regression-test). For the mail rows see the [named template offsets](REVERSE_ENGINEERING.md#wincim-201-mail-and-filing-cabinet) and [mail test](GUI.md#wincim-mail-regression-tests). The dialogs of a session have [their own offsets](REVERSE_ENGINEERING.md#wincim-201-sessions). The original manual and Explore capture referenced in the [desktop guide](GUI.md#wincim-201) support the shell layout. Static measurements do not establish how the original behaved, and reading its code does so only in part.

## Other releases

| Release and screen | Evidence and observed state | Remaining work |
| --- | --- | --- |
| VIDTEX 4.1 terminal | Period TOP prompt description, local terminal commands and separate 256 × 192 RLE page. | Compare line lengths, text modes, key bindings, menu transitions and hardware-specific display against 4.1. |
| CompuServe 3.0.1 Home Desktop | Matching WINCIMR.DLL sidebar images and CS3.CNT index, adjacent review. Sidebar and Mail Center exercised. | Check sign-in, splash timing, exact window proportions and pressed states. |
| 3.0.1 Filing Cabinet, To-Do List, Mail Center and Forums | Switchable tabs and offline sample rows. | Check each against 3.0.1 controls, menus, composition and tasks. Do not reuse WinCIM dialogs without evidence. |
| CompuServe 2000 v5.0 | Matching resource.dll icon and startup image. Two toolbar rows and a channel directory based partly on an earlier advertisement. | Verify v5.0 sign-in, menus, channel pages, mail, account setup, button states and browser frame. |

The screenshot and manual interaction runs used Wine 10, Xvfb and a 96 DPI target. On Windows 11 the four programs were looked at in pictures taken at 96 DPI. Other DPI settings and exact historical typography remain pending across all releases. Only WinCIM signs on to a host. The other three programs are offline samples.
