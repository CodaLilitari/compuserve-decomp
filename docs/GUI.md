# Using the CompuServe desktop clients

Start any client with no arguments. The applications run the project's small demonstration service on the local machine. They do not connect to the historic network. Names, mail, quotes and news come from the local fixtures.

## Artwork on first launch

![Choose either or both WinCIM files](screenshots/desktop-setup.png)

On the first launch of each graphical client, click **Browse** for a file from your original installation or disk, then **Use selected artwork**. You can also paste a full path. Keep these files in a separate folder on a local drive. No original program is started. The client checks the exact file size and SHA-256 before reading images into memory.

| Version | Files to select | What changes |
| --- | --- | --- |
| WinCIM 2.0.1 | Disk 2 `EXPLORE.LIB`, installed `WINCIM.EXE`, or both | The archive provides the banner and twelve Explore tiles. The executable provides ribbon and title icons. |
| CompuServe 3.0.1 | `WINCIMR.DLL` | Startup picture, Home Desktop label and six two-state sidebar buttons |
| CompuServe 2000 v5.0 | `resource.dll` | Startup picture and application icon |
| VIDTEX 4.1 | No file needed | The terminal and RLE page have no optional artwork prompt. |

Choose **Use built-in artwork** to continue without originals. **Decide later** or Esc does this for one session. **Remember my choice on this PC** stores only the selected paths or a built-in preference in the current Windows profile under `HKCU\Software\CodaLilitari\ClassicClients\Artwork`. Each release has a separate setting. If a saved file changes or disappears the client asks again. In **Help → Artwork**, confirm a new choice for the next launch, choose **Reset and ask on next launch** to forget the saved choice or cancel to leave it untouched.

For testing, `--built-in` ignores preferences and explicit paths for one launch. `WINCIM_EXPLORE_LIB` and `WINCIM_ICON_SOURCE`, `CS3_RESOURCE_FILE` or `CS2000_RESOURCE_FILE` override the saved selection. With these set, `--check-artwork` checks the expected inputs without an interactive window or service. The WinCIM test requires both files. See the [resource tables](REVERSE_ENGINEERING.md#local-wincim-201-artwork). Keep the original files and any images displaying them out of commits.

## WinCIM 2.0.1

![Illustrated ribbon and twelve Explore Services buttons](screenshots/desktop-wincim.png)

The Explore Services window is a native MDI child. Move it aside, select a service, or use the Window menu to arrange multiple children. Try **News & Weather**, select a story and then select Weather. Use **Ctrl+G**, type **MAIL** and press Enter. **Ctrl+F** opens the Filing Cabinet. Double-click a folder that has local content. **Esc** closes the active child. The real Go message, command-line targets such as `+CIS:MAIL` and the interactive dialog use the same destination catalog.

**Special → Session Settings** or `--signon` shows the local profile. The password and telephone fields are disabled. The program never needs personal credentials. There is no modem configuration or live sign-in in this view.

![Setup Session Settings](screenshots/desktop-settings.png)

The [WinCIM manual](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=20) describes the ribbon on printed page 12, Go on page 26 and session settings on pages 73–74. The [2.0.1 screenshot on slide 66](https://2023.apricot.net/assets/files/APPS314/satellitebroadbandfo_1677547360.pdf#page=66) shows the Explore window and toolbar. The version-specific menu and resource tables and the twelve sections in the local 2.0.1 media resolve differences between the editions.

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

Try this with the built-in sample message. **Drafts, folders, mail preferences and changes to messages last only until you close WinCIM.** This preview never sends messages, retrieves mail or requests a receipt. Use sample addresses only.

1. Open **Mail → In-Basket** or press **Ctrl+G** and enter `MAIL`. Double-click a message or press Enter. **Reply** starts a draft addressed to the sender. **Forward** copies the text into a new draft. You can also start with **Mail → Create/Send Mail**.
2. Choose **Address**, enter a sample User ID and click **Add**, or double-click a sample from the address book. Select **TO**, **CC** or **BC** before adding it. **OK** accepts the list and **Cancel** leaves the draft's original list alone.
3. Type a multiline message. Switch between **Reformattable** and **Send as shown** to compare wrapping with horizontal scrolling. Choose **Options** to mark importance, sensitivity and receipt. Choose **Out-Basket** to keep the draft. Reopen it via **Mail → Out-Basket**. Saving it again updates the same draft.
4. In the editor, use **File It → New** to create a folder, then **Save** to file a copy. Press **Ctrl+F** from the desktop. Resize the cabinet, rename the folder with **Change**, then open it and the filed copy. **File It** in the reader offers **Copy** and **Move**. Move requires a different folder. Only empty folders can be removed.
5. In **Special → Preferences → Mail**, enable **File Outgoing Messages** and enter an existing folder name. Each subsequent **Out-Basket** action files another copy there unless you clear **Auto-file** on that draft. This is an offline approximation of outgoing filing. **Delete Retrieved Mail** is unavailable.

| Inbox and addresses | Drafts and filing |
| --- | --- |
| ![In-Basket](screenshots/desktop-inbox.png) | ![Read Mail](screenshots/desktop-read.png) |
| ![Recipient List](screenshots/desktop-recipient.png) | ![Create Mail](screenshots/desktop-compose.png) |
| ![Message Options](screenshots/desktop-options.png) | ![Out-Basket](screenshots/desktop-outbox.png) |
| ![File It](screenshots/desktop-file.png) | ![Add New Folder](screenshots/desktop-new-folder.png) |
| ![Filing Cabinet](screenshots/desktop-cabinet.png) | ![Change Folder](screenshots/desktop-change-folder.png) |
| ![Filed messages](screenshots/desktop-folder.png) | ![Filed draft](screenshots/desktop-filed.png) |
| ![Store Message](screenshots/desktop-store.png) | ![Mail Preferences](screenshots/desktop-mail-prefs.png) |

[WinCIM dialog measurements](REVERSE_ENGINEERING.md#wincim-201-mail-and-filing-cabinet) and the [release checklist](GUI_PARITY.md) distinguish measured controls from the local behavior. The controls use 8-point MS Sans Serif with host font substitution. These screenshots were captured from the rebuilt x86 client with `--built-in`, in Wine 10 on a 960 × 640 Xvfb desktop at 96 DPI.

## The other desktops

| Program | Operation | Preview |
| --- | --- | --- |
| `vidtex.exe` | Type a menu number, `GO QUOTES`, `RLE`, `TOP` or `BYE`. The downloaded 256 × 192 graphic occupies a separate page. The terminal emulates the service interaction inside a Windows frame. | ![Text menu](screenshots/desktop-vidtex.png) |
| `cs3.exe` | Switch between Filing Cabinet and To-Do List. The Home Desktop sidebar provides Main Menu, Go, Find, Mail Center, My Information and Learn About. Use `--forums` for the local message reader. | ![CSi desktop](screenshots/desktop-csi.png) |
| `wcs2000.exe` | Use the two-row toolbar and channel directory. Select a channel to read its summary, then double-click to open it. Enter a service keyword in the Go field. | ![CompuServe 2000 desktop](screenshots/desktop-2000.png) |

The [February 1997 PC World review, printed page 92](https://vintageapple.org/pcworld/pdf/PC_World_9702_February_1997.pdf#page=100) and the local CS3.CNT help index document the Home Desktop. The [March 1999 advertisement](https://vintageapple.org/pcworld/pdf/PC_World_9903_March_1999.pdf#page=30) shows the two toolbar rows and a channel page. It predates the specific 5.0 service build. The [1986 service account](https://www.atarimagazines.com/v5n4/GoingOnline.html) describes the TOP prompt. These three layouts are approximations.

## Limits and checks

Some menus, typography, dialogs and content remain incomplete. Host window chrome and fonts vary. Geometry targets 96 DPI. Several categories share the small set of local services. Internet, Sports and Shopping report unavailable content. Printing is unavailable. WinCIM has a session-only mail editor. The other desktops do not yet offer it. There is no web browsing, external messaging or completed offline task processor. The earlier engineering presentations are available with `--diagnostics`, including `--diagnostics --signon` and `--diagnostics --forums`.

The portable service catalog test covers category order, aliases and invalid input. Under Wine 10 on an isolated 960 × 640 display, tests opened News & Weather by mouse, used Ctrl+G and MAIL, opened the cabinet, inspected session settings, selected the CSi Mail Center, and displayed the VIDTEX RLE page. WinCIM loaded the local ribbon and tiles and rejected a same-sized mismatched archive. The UI captures shown here use the built-in drawings. The first-run test rejected an altered archive. Reopening Help allowed the two WinCIM paths to be saved and reused, then replaced with built-in artwork. Direct file entry also loaded the 3.0.1 sidebar and 2000 icon. Native Windows checks cover the noninteractive artwork readers only.

A separate isolated Wine 10 run at 960 × 640 exercised all seven Services dialogs. A bad service name went to Go Failure, then to Find and Search Results. A new Weather favorite was renamed and opened. After restart its saved title and one access were visible in Change. Confirmed deletion, adding and removing a search result, and opening MAIL and PLACES through Go also worked.

### WinCIM mail regression test

Build `test_wincim_mail` explicitly in the Win32 build tree and run `test_wincim_mail.exe` on an isolated desktop. It drives the real mail templates with synthetic data, including a long two-line draft, a recipient, a cancelled option change, a reopened fixed-line message, new folder creation during filing, copy, move and auto-filing with a per-draft override. It needs no original media. A separate Wine 10 run of the client used the menu accelerators, mouse on the ribbon and Forward button, Enter, Esc, Ctrl+F and a cabinet corner drag. The sample draft retained two recipients and both lines when reopened.

### Artwork setup regression test

Build the optional Win32 target `test_art_setup` and run `test_art_setup.exe` on an isolated desktop. It uses a temporary test preference and a simulated source to exercise the real dialog, including deferred setup, one-session use, mismatch handling, saved choices, default focus, cancellation, missing files and reset. It does not open the system picker or verify original image decoding.
