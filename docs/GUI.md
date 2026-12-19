# Using the CompuServe desktop clients

Start any client with no arguments. The applications run the project's small demonstration service on the local machine. They do not connect to the historic network. Names, mail, quotes and news come from the local fixtures.

## WinCIM 2.0.1

![Illustrated ribbon and twelve Explore Services buttons](screenshots/desktop-wincim.png)

The Explore Services window is a native MDI child. Move it aside, select a service, or use the Window menu to arrange multiple children. Try **News & Weather**, select a story and then select Weather. Use **Ctrl+G**, type **MAIL** and press Enter. **Ctrl+F** opens the Filing Cabinet. Double-click a folder that has local content. **Esc** closes the active child. The real Go message, command-line targets such as `+CIS:MAIL` and the interactive dialog use the same destination catalog.

![In-Basket over Explore Services](screenshots/desktop-inbox.png)

**Special → Session Settings** or `--signon` shows the local profile. The password and telephone fields are disabled. The program never needs personal credentials. There is no modem configuration or live sign-in in this view.

![Setup Session Settings](screenshots/desktop-settings.png)

The [WinCIM manual](https://archive.computerhistory.org/resources/access/text/2024/06/102751645-05-01-acc.pdf#page=20) describes the ribbon on printed page 12, Go on page 26 and session settings on pages 73–74. The [2.0.1 screenshot on slide 66](https://2023.apricot.net/assets/files/APPS314/satellitebroadbandfo_1677547360.pdf#page=66) shows the Explore window and toolbar. The version-specific menu and resource tables and the twelve sections in the local 2.0.1 media resolve differences between the editions.

### Optional artwork from a local copy

The session starts with independent GDI drawings by default. Use **Special → Load local Explore artwork** to choose the 2.0.1 disk 2 file for this session. For the complete ribbon and Explore window on startup, give the process the two matching file paths. Use the original executable as a data source only. Keep the originals separate from the rebuilt program.

```powershell
$env:WINCIM_EXPLORE_LIB = 'D:\WinCIM201\disk2\EXPLORE.LIB'
$env:WINCIM_ICON_SOURCE = 'D:\WinCIM201\installed\WINCIM.EXE'
.\wincim.exe --check-artwork
.\wincim.exe
```

The optional check returns zero when the matching archive, icons and both GIFs decode, and one otherwise. It opens no windows or network session. During a normal launch either source can be used independently. The program checks file size and SHA-256 before decoding. Only in-memory pixels and icon handles are used. No retail code runs and there is no installation, cache, network fetch or registry setting. Omit both variables to use only the built-in drawings. Do not commit local media or screenshots containing it. See the [resource table](REVERSE_ENGINEERING.md#local-wincim-201-artwork).

## The other desktops

| Program | Operation | Preview |
| --- | --- | --- |
| `vidtex.exe` | Type a menu number, `GO QUOTES`, `RLE`, `TOP` or `BYE`. The downloaded 256 × 192 graphic occupies a separate page. The terminal emulates the service interaction inside a Windows frame. | ![Text menu](screenshots/desktop-vidtex.png) |
| `cs3.exe` | Switch between Filing Cabinet and To-Do List. The Home Desktop sidebar provides Main Menu, Go, Find, Mail Center, My Information and Learn About. Use `--forums` for the local message reader. | ![CSi desktop](screenshots/desktop-csi.png) |
| `wcs2000.exe` | Use the two-row toolbar and channel directory. Select a channel to read its summary, then double-click to open it. Enter a service keyword in the Go field. | ![CompuServe 2000 desktop](screenshots/desktop-2000.png) |

The [February 1997 PC World review, printed page 92](https://vintageapple.org/pcworld/pdf/PC_World_9702_February_1997.pdf#page=100) and the local CS3.CNT help index document the Home Desktop. The [March 1999 advertisement](https://vintageapple.org/pcworld/pdf/PC_World_9903_March_1999.pdf#page=30) shows the two toolbar rows and a channel page. It predates the specific 5.0 service build. The [1986 service account](https://www.atarimagazines.com/v5n4/GoingOnline.html) describes the TOP prompt. These three layouts are approximations. The WinCIM artwork option applies only to WinCIM.

## Limits and checks

The menu subset, typography, dialogs and content are incomplete. Host window chrome and fonts vary. Geometry targets 96 DPI. Several categories share the small set of local services. Internet, Sports and Shopping report unavailable content. Printing and composing mail are disabled. There is no web browsing, external messaging or completed offline task processor. The earlier engineering presentations are available with `--diagnostics`, including `--diagnostics --signon` and `--diagnostics --forums`.

The portable service catalog test covers category order, aliases and invalid input. Under Wine 10 on an isolated 960 × 640 display, tests opened News & Weather by mouse, used Ctrl+G and MAIL, opened the cabinet, inspected session settings, selected the CSi Mail Center, and displayed the VIDTEX RLE page. WinCIM loaded the local ribbon and tiles and rejected a same-sized mismatched archive. The UI captures shown here use the built-in drawings. Native Windows checks cover the artwork decoder only.
