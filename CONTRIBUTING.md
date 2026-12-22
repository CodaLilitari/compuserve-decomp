# Contributing

## Windows match their release

Every change to a window must move it toward the look and behavior of its exact original release. The [acceptance criteria](AGENTS.md) cover layout, input, artwork and evidence. Original artwork stays optional and local: people choose their own files in the first-run window, use the built-in artwork, and can change that later without a script.

## Clean-room rules

1. **Never commit original CompuServe, H&R Block, SPRY or AOL programs, installers, help files, sounds, fonts or pictures**, and no screenshots that show original artwork.
2. Keep originals in `reference/` and dumps made from them in `analysis/`. Git ignores both. [How to unpack them](docs/REVERSE_ENGINEERING.md#unpacking-the-originals).
3. Resource numbers, sizes, layouts of messages and files, protocol strings and your own code are fine.
4. Read originals as data. Never run them.

## Finding out how the original works

1. **Ask the right file.** `WINCIM.EXE` 2.0.1 has its own code for packets and messages. The library on the same disk belongs to the dialer.
2. **List the messages of a protocol**, field by field:
   ```bash
   pip install capstone
   python3 tools/hmi_calls.py reference/extracted/unpacked/wincim-2.0.1/WINCIM.EXE 3
   ```
   The numbers are in [the protocols](docs/PROTOCOLS.md#6-the-other-services). `CCT240C.DLL` of WinCIM 2.5 has the same functions with their names.
3. **Look at who fills in and who shows a field.** Its type alone says nothing about its meaning. Mark a guess as "our reading".
4. **Write down addresses**, in the code and in [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md).
5. **Write the bytes of the original into a test.** Our client and our host understand each other even when both are wrong. That happened here: they passed all their tests with texts that no real WinCIM could have read.

## Before opening a pull request

```bash
cmake -S . -B build-host -GNinja && cmake --build build-host && ctest --test-dir build-host --output-on-failure
cmake -S . -B build-win32 -GNinja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake && cmake --build build-win32 --target all desktop_tests
tools/check_desktop.sh build-win32         # The desktops, the host and the command line client under Wine
```

GitHub repeats all of this, adds a build with memory checks, and runs the script on Windows itself, too. On Linux the script needs 32-bit Wine and Xvfb.

- **Code that reads data from a host, a member or a file** belongs in `tests/fuzz_cis.cpp`, too. The second line of that file says how to build it.
- **Checks in tests** use `CHECK` from `tests/check.h`. `assert()` disappears from optimized builds, together with the call inside it.
- **With the originals at hand**, run `python3 tools/check_export_parity.py`. `test_cis_core` then also reads the original `CABINET.DAT`, `FAVORITE.DAT`, `QUOTES.DAT` and a GIF.
- **Update** the [status table](docs/DECOMP_STATUS.md), the [screen checklist](docs/GUI_PARITY.md) and [HANDOFF.md](HANDOFF.md). Say what does not work yet.

Code and documents here are under the [MIT License](LICENSE).
