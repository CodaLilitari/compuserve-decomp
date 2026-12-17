# CompuServe Wire Protocols & Local File Formats

Every constant, opcode, polynomial, and byte offset below is verified directly from retail CompuServe binaries (`VIDTEX.II`, `CCTC230.DLL`, `CCT240C.DLL`, `cctn240c.dll`, `GOCSERVE.EXE`, `FC210.DLL`, `CABINET.DAT`, `FAVORITE.DAT`, `QUOTES.DAT`, `TERMIN.DLL`, `cs.exe`).

---

## 1. Gateway Logon & ESC-I Terminal Identification

1. **TCP/IP Gateway:** `Gateway.CompuServe.com` (default `IPConnectTimeout = 20` seconds, `CCTC230.DLL seg41:05E1`; `IPInboundPort = 0` falls back to `telnet` port 23 or configured port).
2. **Host Logon Sequence (`CCTC230.DLL DS:0x0A28..0x0AA0`):**
   - Host prompts `Host Name:` -> client sends `CIS\r`
   - Host prompts `User ID:` -> client sends `<UserID>;HMI*PC3\r` (enables Host-Micro Interface)
   - Host prompts `Password:` -> client sends `<Password>\r`
   - Logoff command: `/LOG\r`
3. **ESC-I Terminal Probe (`0x1B 0x49`):**
   - **VIDTEX v4.1 (Apple II, `VIDTEX.II $49FD`):** `#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB`
   - **CompuServe 3.0.1 Terminal (`TERMIN.DLL`):** `#IBXVIS1,PB,DT,CA,GF`
   - **Checksum (`CONSENDESCIRESPONSE`, `CCTC230.DLL seg20:048C`):** Client transmits the ASCII ID string, computes the unsigned 16-bit sum of all bytes in the ID string, and appends `wsprintf("%u\r", sum)` (`DS:0x0B04`).

---

## 2. `CONENCRYPT` / `CONDECRYPT` Credential Obfuscation

Verified identically in Win16 `CCTC230.DLL` (`seg20:0692`, `seg20:0700`, core `seg20:0784`) and Win32 `cctn240c.dll` (`0x4DD78`):

- **Fixed block size:** 24 bytes (`0x18`), encoded as 48 uppercase ASCII hex characters (`"%2.2X"`, `DS:0x0B14`).
- **Hardcoded 17-byte key (`DS:0x0B1A` & `DS:0x0B2C`):** `"F}G!m{6~c[u>:o]w+"`
- **Core involutive transform (`seg20:0784`):**
  ```c
  for (int i = 0; i < 24; ++i) {
      buf[i] ^= (uint8_t)(key[i % 17] | 0x80);
  }
  ```

---

## 3. CompuServe B / Quick-B / B+ Transport Layer

Verified in `CCTC230.DLL` (`seg14`, `seg15`, `seg46:0044`, `seg46:0244`, `DS:0x18E8`):

### Handshake & Framing
- Host sends `ENQ` (`0x05`).
- Client (`BPSEENENQ`, `seg15:0AF6`) responds with **`DLE '+' '+' DLE '0'`** (`0x10 0x2B 0x2B 0x10 0x30`) to advertise B+ capability and synchronize sequence counter to `'0'`.
- **Packet frame:** `DLE 'B' <seq '0'..'9'> <DLE-quoted payload> ETX <DLE-quoted checksum/CRC>`
  - Sequence number cycles `(seq + 1) % 10` (`seg15:0D8E`); sliding window has **5 ring slots** (`seg15:0DE3`).
  - **ACK:** `DLE <seq '0'..'9'>` (`0x10`, `'0' + seq`).
  - **NAK:** `NAK` (`0x15`).
  - **B+ Capability Packet:** Payload type `'+'` negotiates window size, max packet size (units of 128 B), and checksum/CRC mode.
- **DLE Quoting:** Control bytes in the negotiated mask (always including `DLE 0x10`, `ETX 0x03`, `ENQ 0x05`, `NAK 0x15`, `XON 0x11`, `XOFF 0x13`) are transmitted as `DLE` followed by `(byte + 0x40)` for `0x00..0x1F` (or `(byte - 0x40)` for `0x80..0x9F`).

### Three Retail Integrity Modes (`DS:0x18E8` Descriptor Table)
| Mode | Routine | Init Seed | Algorithm | Wire Size |
|---:|---|---:|---|---:|
| 0 | `seg15:0084` / `seg15:00E2` | `0x0000` | Classic B 8-bit rolling checksum: `chk = rotl1_carry(chk); chk = add_carry(chk, b)` | 1 byte |
| 1 | `seg15:0106` / `seg15:014E` | `0xFFFF` | MSB-first **CRC-16-CCITT** (poly `0x1021`, table `seg46:0044`) | 2 bytes (BE) |
| 2 | `seg15:0184` / `seg15:01C6` | `0xFFFF` | Reflected **CRC-16-CCITT** (poly `0x8408`, table `seg46:0244`) | 2 bytes (LE) |

---

## 4. Host-Micro Interface (HMI) Binary Protocol

Verified from `CCTC230.DLL` (`seg26`–`seg29`), `CCT240C.DLL` (`seg32`–`seg54`), and US Patent 5,737,538:

### Packet Header (`HMIINITPACKET`, `seg27:00CA`)
Every HMI PDU carried inside a B+ packet begins with 2 bytes:
```
+--------+--------+-----------------------+
| CAP_ID |  PTI   |   Typed Fields ...    |
+--------+--------+-----------------------+
  1 byte   1 byte        variable
```

### Wire Primitives (`seg27` & `seg28`)
- **`BYTE` / `WORD` / `LONG`:** 1 / 2 / 4 bytes little-endian.
- **`XCOUNT` (`HMIPUTXCOUNT` `seg27:01B0`, `HMIGETXCOUNT` `seg27:0A40`):** 1-or-2-byte 7-bit LE varint (`0..32767`): if `v < 0x80`, emit `v`; else emit `(v & 0x7F) | 0x80`, then `v >> 7`.
- **`COUNT24` (`HMIPUTCOUNT24` `seg27:01F8`):** 3-byte unsigned little-endian integer.
- **`DATE` (`HMIPUTDATE` `seg27:0386`):** 16-bit MS-DOS packed date `(year_since_1980 << 9) | (month << 5) | day`.
- **`TIMESTAMP4` (`HMIPUTTIMESTAMP4` `seg27:0326`):** `time_word = (hour << 11) | (min << 5) | (sec / 2)` followed by `date_word`.
- **`SIXBIT` (`HMIASCIITOSIXBIT` `seg28:031E`, `HMISIXBITTOASCII` `seg28:0000`, `SIXBIT_EMIT` `seg28:06F8`):** Four 6-bit symbols (`c - 0x20`) packed LSB-first into 24-bit words (3 bytes), with escape codes `\` (`0x5C`, caps/shift), `#` (`0x23`, extended), `^` (`0x5E`, single-char shift), `$` (`0x24`, space run), and `%` (`0x25`, newline `0x0A`).

### Verified CompuServe Application Protocol (CAP) & PTI Table (`CCT240C.DLL`)
| CAP ID | Subsystem | Verified Request / Control PTIs |
|---:|---|---|
| Common | **HMI Core** | `0x01` SUCCESS, `0x02` FAILURE, `0x03`/`0x07` TERMINATE, `0x04` DATA, `0x05` END_OF_DATA, `0x0A` INVOKE_RESP, `0x0B` RESUME, `0x0D` GET_QUOTES, `0x0F` RESYNC, `0x11` TEST, `0x12` GET_WEATHER, `0x18` GET_TICKERS, `0x1A` MD_SEARCH_MEMBERS, `0x1E` PROMPT_RESP |
| `0x01` | **DAP** (Display/Directory) | `0x20` GET_CONFIG, `0x24` GET_PAGE, `0x25` GET_PAGE_REL, `0x26` GET_PAGE_COND, `0x2A` ARTICLE_READ, `0x2C` TOPIC_FIND, `0x2F` RECEIVE_FILE_OFFSET, `0x34` GET_EXPAND_MENU, `0x3C` DOCUMENT_SEARCH, `0x3F` READ_ABSTRACT, `0x40` GET_DB_CONFIG, `0x42` ACCESS_DB |
| `0x02` | **EMP** (EasyPlex Mail) | `0x20` GET_CONFIG, `0x21` SEARCH_MSG, `0x23` GET_MSG_HEADER, `0x25` GET_CONFIRMATION, `0x27` READ_MSG_CONTENTS, `0x2E` READ_RECIPIENTS, `0x31` RECEIVE_MSG_CONTENTS |
| `0x03` | **FAP** (Forums / SIGs) | `0x20` READ_CONFIG, `0x24` GET_BULLETIN_CONFIG, `0x2B` MSG_BODY_READ, `0x2C` READ_REPLIES, `0x30` MD_SEARCH, `0x33` MSG_SEARCH, `0x3C` GET_MSG_COUNTS, `0x3E` GET_INTERESTS, `0x44` READ_MESSAGE_HEADERS, `0x45` GET_MESSAGE_MAP, `0x48` READ_NEW_MSGS, `0x85` READ_FILE_DESC, `0x87` FIND_FILE, `0x8F` FILE_VIEW |
| `0x06` | **NSP** (News Service) | `0x20` GET_CONFIG, `0x22` AGREE, `0x23` GET_WIRE_INFO, `0x25` GET_FOLDER_OVERVIEW, `0x27` FOLDER_SEARCH, `0x2A` READ_STORY_HEADER, `0x2D` READ_STORY, `0x2F` DELETE_STORY, `0x32` ADD_FOLDER, `0x34` GET_FOLDER_INFO, `0x36` DELETE_FOLDER, `0x38` BULLETIN_READ |
| `0x0A` | **DPP** (Dialog Page) | `0x26` SEND_INTERACT_RESP, `0x28` EXPAND_LIST_OFFSET, `0x2A` SEND_EDIT, `0x2C` SEND_HELP, `0x30` RECEIVE_FILE_OFFSET, `0x32` SEND_GET_RESP, `0x35` SEND_EDITBOX |
| Parent | **RTC** (CB Simulator / Conf) | Uses parent CAP (`pdb+0x28`): `0xCE` BROADCAST, `0xD1` CREATE_ROOM, `0xE6` GET_CONFIG, `0xE8` SET_NICKNAME, `0xEA` LEAVE_GROUP, `0xEB` JOIN_GROUP, `0xF1` SEARCH_USERS, `0xF6` SEND_TO_ROOM, `0xF7` SEND_TO_GROUP, `0xF8` SEND_TO_USER, `0xF9` ENABLE_EVENTS, `0xFA` IGNORE_USER, `0xFB` LISTEN, `0xFC` ADD_TO_GROUP |

---

## 5. CompuServe Graphics Formats (RLE & GIF87a/89a)

- **CompuServe RLE (`ESC G`):** Preceded by `ESC 'G' 'M'` (128×96 medium-res) or `ESC 'G' 'H'` (256×192 high-res), terminated by `ESC 'G' 'N'`. Alternating black/white run-length bytes encoded as printable ASCII `0x20 + run_len` (`0..95` pixels per byte).
- **CompuServe GIF87a / GIF89a:** Invented by Steve Wilhite at CompuServe (1987). Retail WinCIM explore graphics (`0003101G.000`, `0003121G.000`) use standard `GIF87a` LZW with 8-bit global color tables.

---

## 6. Local WinCIM Binary Formats & IPC

- **WinCIM `GO` IPC (`GOCSERVE.EXE`, `seg1:13F6..15D3`):**
  - Looks up `WIN.INI` `[GO] Window` (default `"cim:main"`).
  - If `FindWindow("cim:main", NULL)` succeeds, allocates a global atom for the target keyword and calls `PostMessage(hwnd, 0x7F0D, atom, 0)` (`WM_CIM_GO = 0x7F0D`).
  - Otherwise reads `[GO] Executable` (default `"wincim.exe"`) and executes `wincim.exe +<target>`.
- **`CABINET.DAT` & `AKEYS.DAT` (WinCIM Filing Cabinet):**
  - 20-byte header: `"CIM KEYFILE\x1a"` (12 B) + `uint32_le flags` (`0`) + `int32_le free_head` (`-1`).
  - Followed by fixed 30-byte folder entries: `char name[11]`, `char dir_name[11]`, `uint8_t reserved[8]`.
  - Companion B-tree index files (`FOLDER.IDX`, `CDATE.IDX`, `FILE.IDX`, `DSUBJECT.IDX`, `DNAME.IDX`, `EADDRESS.IDX`, `TYPE.IDX`): 6-byte header + 1024-byte index pages (`1030` bytes initial empty size).
- **`FAVORITE.DAT`:** `uint8_t version (2)` + `uint16_le count` + `count` records of `{ uint8_t flags, uint8_t title_len, char title[], uint16_le icon_id, uint8_t svc_len, char svc[] }`.
- **`QUOTES.DAT`:** `uint8_t version (1)` + `uint8_t count` + `count` length-prefixed ticker strings (retail default: `"hrb"` — H&R Block).
