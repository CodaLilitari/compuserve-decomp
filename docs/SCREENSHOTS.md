# Earlier engineering views

Before the clients got the windows of the originals, they showed what happens inside: requests, packets, checks and loaded libraries. `--diagnostics` still opens these views. **They do not show how CompuServe's programs looked.** The [desktop guide](GUI.md) does.

Everything in them comes from the sample service inside the program: mail, forum, CB lines, quotes, weather and news are made up. The icons, the RLE picture and the GIF are drawn by this project.

## VIDTEX 4.1: `vidtex.exe --diagnostics`

![Terminal text beside a 256 x 192 RLE picture](screenshots/vidtex-1985.png)

The identification of the Apple II program with its sum, 2340, then the menu, CB lines and quotes as text. The picture on the right came as RLE over B+ packets.

## WinCIM 2.0.1: `wincim.exe --diagnostics`

| Services, forum, mail and CB | With `--signon`: settings, Favorite Places and Go |
|---|---|
| ![Four panes with sample data](screenshots/wincim-1995.png) | ![Three windows about signing on](screenshots/wincim-signon-go.png) |

The view on the right shows WinCIM's own identification and the result of `CONENCRYPT` on a sample text. Its buttons and fields have no function. The [real session settings](GUI.md#signing-on) are in the ordinary client. The window class is `cim:main`, and it accepts the Go message `7F0Dh` of `gocserve.exe`.

## CompuServe 3.0.1: `cs3.exe --diagnostics`

| Loaded libraries, forum, news and CB | With `--forums`: forum, mail and folders |
|---|---|
| ![Plug-ins and sample data](screenshots/csi301-1996.png) | ![Three windows with sample data](screenshots/csi301-forums-mail.png) |

These load `gtbn240c.dll`, `fcfold32.dll` and the five plug-ins from the folder of the program and call them. The folders are the three that `fcfold32.dll` keeps in memory. With `--forums` the program posts the third message itself.

## CompuServe 2000: `wcs2000.exe --diagnostics`

![Channels on the left, loaded libraries on the right](screenshots/cs2000-1999.png)

This one calls `csddial.dll`, `sysres.dll` and `dragman.dll`. The first two give [fixed answers](DECOMP_STATUS.md#libraries): "CONNECTED" and "85%" say nothing about the computer.

## Taking pictures again

**Signing on and mail on a host**, 13 pictures for the [desktop guide](GUI.md#signing-on). Needs ImageMagick and what the desktop check needs:

```bash
CIS_PICTURES=docs/screenshots tools/check_desktop.sh build-win32
```

**One of the views above**, on a private screen under Wine:

```bash
xvfb-run -a -s "-screen 0 960x640x24" bash -c '
    cd build-win32
    wine explorer /desktop=Win32,960x640 wincim.exe --diagnostics & sleep 8
    import -window root ../docs/screenshots/wincim-1995.png
    wineserver -k'
```

**The two diagrams:**

```bash
dot -Tpng -Gdpi=150 docs/diagrams/eras-evolution.dot -o docs/screenshots/eras-evolution.png
dot -Tpng -Gdpi=150 docs/diagrams/architecture.dot -o docs/screenshots/architecture-graph.png
```

Publish only pictures with built-in artwork.
