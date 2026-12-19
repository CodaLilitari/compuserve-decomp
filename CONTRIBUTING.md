# Contributing to `compuserve-decomp`

## Standing GUI parity requirement

Every desktop change must move the client toward the documented appearance and behavior of its exact original release. Follow the [GUI acceptance criteria](AGENTS.md) for layout, input, artwork and runtime evidence. Keep original media optional and local. Users must be able to choose their own files in a first-run window, use built-in artwork and change that choice later without a script.

## Clean-Room & Legal Rules
1. **Never commit proprietary retail CompuServe files** — no original `.exe`, `.dll`, `.hlp`, `.wav`, `.gif`, `.fon`, `.scr`, `.lib`, `.iso`, or `.img` files from CompuServe, H&R Block, SPRY, or AOL.
2. Local archival baselines live strictly under `reference/` (gitignored) and are verified locally with `python3 tools/verify_reference.py`.
3. Every protocol constant, CAP/PTI opcode, file-format offset, or DLL export added to `include/` or `src/` must cite its exact binary receipt (module + VA or NE `seg:offset`) in `docs/REVERSE_ENGINEERING.md`.

## Local Development & Verification Workflow
```bash
# 1. Host build + unit & live TCP loopback tests
cmake -S . -B build-host -GNinja
cmake --build build-host
ctest --test-dir build-host --output-on-failure

# 2. Cross-compile all 22 Win32 x86 binaries (7 EXEs + 15 DLLs)
cmake -S . -B build-win32 -GNinja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake
cmake --build build-win32

# 3. Optional local binary receipts (requires local retail baselines in reference/)
python3 tools/verify_reference.py
python3 tools/check_export_parity.py
```

## Provenance & Authorship
All code and original documentation in this repository is licensed under the MIT License (see `LICENSE`).
