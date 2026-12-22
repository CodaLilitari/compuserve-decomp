# CompuServe protocols and local file formats

How a CompuServe terminal and its host talk, and what WinCIM keeps on disk. Everything was read from the original programs unless a line says **our reading** (nothing in them shows the meaning) or **our choice** (this project made it up). [Reverse engineering](REVERSE_ENGINEERING.md) names the files and addresses.

| Part | Read from | In this project |
| --- | --- | --- |
| [Sign-on](#1-signing-on) | WinCIM 2.0.1 with its scripts, `CCT240C.DLL` | Complete for WinCIM over TCP |
| [B+ packets](#2-b-packets) | WinCIM 2.0.1, `CCTC230.DLL`, `CCT240C.DLL` | Complete for messages. File transfer with B+ is not built |
| [HMI messages](#3-hmi-messages) | The same three | Complete |
| [Session and mail](#4-the-session) | WinCIM 2.0.1, `CCT240C.DLL` | Complete for what WinCIM uses |
| [Other services](#6-the-other-services) | Request numbers from `CCT240C.DLL` | Samples in layouts of this project |

**No original host is left, and nobody has tried an original WinCIM against `cis_server` yet.** The tests spell out the bytes that WinCIM's code produces and expects, and the server answers them as that code requires.

Numbers with an `h` are hexadecimal. `97:0560` is segment 97, offset 0560h of the 16-bit `WINCIM.EXE` 2.0.1.

## 1. Signing on

The first part is text. WinCIM runs the script `CSERVE.SCR` over a TCP connection:

| The host writes | WinCIM answers, each time with CR |
| --- | --- |
| `Host Name:` | `CISAGREE`, or `CPS` over a modem |
| `User ID:` | `70000,1234;HMI*PC3/INT:60` |
| `Password:` | the password |

After the password the script waits for `CompuServe`, `ESC [ >`, ACK or `ESC I`. `? LOG` or `??LOG` followed by a code means trouble: `INE` wrong number or password, `ISX` or `INS` wrong syntax, `SIL`, `SIU`, `SNA` or `STU` not available, `UTL` too many users. After the first failure WinCIM sends `^C`, waits for `User ID` and tries the same again once.

Then the host asks the program itself:

| The host sends | Meaning | Answer |
| --- | --- | --- |
| `ESC I` | Who are you? | The identification, the sum of its characters in decimal, CR |
| `ESC [ > 0 q` | Which protocols? | `#1,2,3,6,8,10,11` CR |
| `ESC [ > 1 ; 1 p` | Begin with protocol 1 | `#1,3,1,4,2,0;613` CR |
| ACK, or NAK to hear it again | | |

The last answer holds the protocol, its version, the transport (1 is B+), a level that is always 4, how [strings](#strings) travel, a character set, and the sum of everything up to the semicolon.

| Program | Identification |
| --- | --- |
| VIDTEX 4.1 | `#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB` |
| WinCIM 1.4 | `#WinCIM:1.4:W,PB,CH1,DT,CA,GF,GJ,AP,GI1882801E0,+` |
| WinCIM 2.0.1 | `#WinCIM:2.0.1:W,PB,CH1,DT,CA,GF,GJ,GP,LA1,CO0,AP,MS,GI1882801E0,+` |
| CompuServe 3.0.1, terminal | `#IBXVIS1,PB,DT,CA,GF` |

WinCIM builds its line when it is asked. `LA` and `CO` are the language and country settings, `AP` stands there when it wants HMI and `MS` over WinSock. `GI1` carries the colors and then the width and height of the screen in hexadecimal, here 640 × 480.

`Gateway.CompuServe.com` was the address of the service. WinCIM connects to TCP port 4144 unless `IPInboundPort` in its settings names another one, and `cis_server` listens there. `CCTC230.DLL` waits 20 seconds for a connection.

## 2. B+ packets

After the ACK everything travels in packets that are numbered, checked and repeated when they get lost.

```
DLE 'B' number  type data ...  ETX check
```

- **Number:** `0` to `9`, then `0` again. The answer to a good packet is `DLE` and its number. The answer to a damaged one is `NAK`.
- **Type:** `L` a whole message or the end of one, `M` a message that goes on, `+` settings, `F` failure with a text for the user. Files have more types, which this project does not use.
- **Quoting:** a control character `c` below 20h becomes `DLE` and `c + 40h`. From 80h to 9Fh it becomes `DLE` and `c - 20h`. ETX, ENQ, DLE, XON, XOFF and NAK must be quoted, the others may be.
- **Lost packets:** after 30 seconds without an answer the sender asks with `ENQ ENQ`. The receiver repeats its last answer, and the sender goes on behind that packet. Five tries, then the connection has failed.

| Check | How | Bytes |
| ---: | --- | --- |
| 0 | Sum of 8 bits: rotate left with carry, add with carry | 1 |
| 1 | CRC-16, polynomial 1021h, begins with FFFFh | 2, high byte first |
| 2 | CRC-16, polynomial 8408h, begins with FFFFh, complemented | 2, low byte first, and an RS (1Eh) behind every packet and every answer |

**Agreeing.** The host sends `ENQ`. The terminal answers `DLE + + DLE 0`. Each side then sends one `+` packet with check 0 and a common row of numbers, the host first. The smaller value counts, and from then on both directions count on their own.

| Byte | In the `+` packet | WinCIM 2.0.1 | `CCT240C.DLL` |
| ---: | --- | ---: | ---: |
| 1, 2 | Packets that may be on their way, sending and receiving | 2, 2 | 4, 4 |
| 3 | Data in a packet, in units of 128 bytes | 8 | 8 |
| 4 | Best check | 1 | 2 |
| 5 | Quoting level | 1 | 1 |
| 6 | Packets carry messages in both directions | 1 | 1 |
| 7 to 14 | One bit for each character that needs quoting | `14 00 D4 00 …` | `14 00 D4 02 …` |
| 15 to 17 | Download recovery, upload recovery, file information | 2, 0, 1 | 2, 0, 1 |

`CCTC230.DLL` of 1995 has the values of `CCT240C.DLL` with windows of 1.

## 3. HMI messages

A message begins with two bytes: the **protocol** and the **type**. Typed fields follow, without names or lengths.

| Field | Bytes |
| --- | --- |
| BYTE, WORD, LONG | 1, 2 or 4, low byte first |
| COUNT | One byte below 80h. Otherwise the low 7 bits with 80h, then the rest. Up to 32,767 |
| COUNT24 | 3, low byte first |
| TIME | DOS time, then DOS date, a WORD each. The time counts in steps of two seconds and has no zone |
| STRING | See below |
| list | A BYTE with the number of entries, then the entries |

### Strings

The program chooses when the protocol [starts](#1-signing-on): 1 for bytes with a zero at the end, 0 for packed text with 7-bit characters, 2 for packed text with Latin-1. WinCIM uses 2.

Packed text needs six bits for most characters. A symbol is a character from space to `_`, minus 20h. Four symbols fill three bytes, the first one in the lowest bits. Symbol zero ends the string. No byte follows the one that holds it.

| Written | Means |
| --- | --- |
| a letter | the small letter |
| `$`, `%` | a space, a line feed |
| `^x` | one capital letter, or a character without a symbol of its own |
| `\x` | from here on the other case, or a Latin-1 character |
| `#x`, `#@x` | a control character, or a character from 80h on |

So `Mail` travels as `^MAIL` and `GO Mail` as `\GO$M\AIL`.

### Types that every protocol has

| Type | Name | Fields and meaning |
| ---: | --- | --- |
| 01 | SUCCESS | BYTE request |
| 02 | FAILURE | BYTE request, BYTE reason, STRING for the user |
| 03, 07 | TERMINATE | The session ends. No answer |
| 04 | DATA | BYTE request, then a piece. **Nothing behind the request is the end** |
| 05 | ABORT | BYTE request. Whoever sends or receives the pieces has changed his mind |
| 06 | SHUTDOWN | BYTE. The host is about to end the session |
| 08 | VERSION | BYTE protocol. The answer has the same type and BYTE version |
| 09 | INVOKE | BYTE protocol. The host goes on in that protocol |
| 0A | INVOKE RESPONSE | BYTE version, in the new protocol |
| 0B | RESUME | Back to the protocol in the first byte. Answered with SUCCESS |
| 0F | RESYNC | Forget what is under way. **Everything before its SUCCESS is old** |
| 11 | TEST | Answered with SUCCESS |
| 1C | NOTICE | BYTE kind, STRING for the user, at any time |
| 0C, 10, 13, 16 | | Start the packets again, please wait, billing, prompts. WinCIM knows them, `cis_server` does not send them |

## 4. The session

WinCIM and the host after the packets are agreed, with strings shown in quotes:

```
WinCIM  01 20  14 01                         hello
host    01 21  WORD flags, TIME last visit, STRING port, STRING service, STRING,
               COUNT waiting messages, and with flag 40h two more STRINGs
WinCIM  01 24  "CIS:MAILHMI"                 go to mail
host    01 09  02                            goes on in protocol 2
WinCIM  02 0A  04                            in version 4
WinCIM  02 20  "" "" 00 00                   settings, see the next section
...
WinCIM  01 0B                                leaves mail
host    01 01  0B
WinCIM  01 03                                signs off
```

Flags of the welcome: 1 mail is waiting, 2 "What's New", 4 an alert, 8 the executive option. WinCIM shows the time as Last Access and the port in its Connection window. It puts the service in front of page names that have none.

**Cancel.** When the user stops a transfer, WinCIM sends ABORT with the request and then RESYNC, and throws away everything before `02 01 0F`. The connection stays.

## 5. Mail

Protocol 2, called EMP in the libraries. The layouts are the same in `WINCIM.EXE` 2.0.1 and `CCT240C.DLL`. The meanings come from the parts of WinCIM that fill in or show the fields.

Three things are easy to get wrong. **Contents, positions and recipients count from 1.** The first text in the list and in a new message is the **subject**, the second one the sender's **name**. Type 05 is not the end of anything.

| Type | Fields |
| ---: | --- |
| **20** settings | STRING address, STRING password, WORD. WinCIM sends them empty. What they are is our reading |
| **2A** answer | 4 × BYTE, TIME, 7 × WORD, COUNT, COUNT most recipients of one message (0 for any number). WinCIM uses only the last one |
| **21** list | BYTE most messages in one answer, WORD last number known, BYTE fields, list of terms (BYTE kind, STRING) |
| **22** answer | BYTE fields, list of messages: WORD number, STRING subject, STRING sender's name, then the fields that were asked for: 01 STRING id (our reading), 02 TIME sent, 04 LONG size, 08 WORD options, 10 LONG postage due in cents |
| **23** header | WORD number, WORD fields |
| **24** answer | WORD fields, then in this order: 001 STRING id, 002 TIME sent, 004 STRING sender's address, 008 WORD options, 100 WORD number of recipients and WORD number of copies (each only with its list), 010 list of recipients, 020 list of copies (STRING name, STRING address), 040 STRING id of the message that it answers, 200 TIME expiration, 080 list of contents |
| **2E** more recipients | WORD number, WORD first recipient, BYTE most, WORD first copy, BYTE most |
| **2F** answer | List of recipients, list of copies |
| **27** one piece | WORD number, BYTE content, COUNT24 position, WORD most bytes. Answered with one DATA |
| **31** everything | The same fields. Answered with DATA until the end |
| **28** new message | WORD flags, STRING subject, STRING sender's name, then with their flags: 01 TIME release, 02 TIME expiration, 04 STRING id of the message that it answers, 10 WORD number of recipients. Then the first 16 recipients (STRING name, STRING address, WORD options, BYTE 0 To, 1 copy, 2 blind copy) and a list of contents (LONG size, BYTE type, LONG) |
| **30** | The next 16 recipients, as often as needed |
| **2D** answer | LONG surcharge in cents, COUNT problems, for each a COUNT recipient and a BYTE reason |
| **29** content | BYTE number, STRING additional information, STRING file name. Answered with SUCCESS, then DATA in the other direction until the end |
| **25**, **26** | Did it work? 4 × BYTE, TIME, STRING. **WinCIM never asks.** That the first BYTE is zero for a delivered message is our reading |
| **2B** disposition | List: BYTE action (4 delete, 2 keep until a TIME that follows), WORD number |
| **2C** answer | List: WORD number, BYTE reason. **Only the ones that failed** |

A content in a header is BYTE number, LONG size, STRING additional information, STRING file name, BYTE type, LONG.

**Options** are one WORD: bits 0 to 2 importance (0 low, 1 normal, 2 high), bits 3 to 5 sensitivity (0 normal, 1 personal, 2 private, 3 confidential), bit 6 receipt.

**Search terms:** 0 subject, 1 sender, 2 importance and 3 sensitivity as a digit, 5 everything (always the first one, with an empty string), 6 dates. The host returns the messages for which all of them hold, which is our reading. Dates look like `950301:950331`, and either side may be missing. WinCIM prints the year minus 1900, so 2026 is `126`.

| Type of a content | Travels as |
| --- | --- |
| 0 text as shown, lines end with CR LF | strings |
| 4 text file | strings |
| 5 reformattable text | strings |
| 2 GIF, 3 binary, 6 JPEG, 10 PNG | bytes |

**Reformattable text** is what Create Mail makes unless told otherwise. A line feed is only a place to wrap. `@b` in front of it makes it a real one, and so does white space or another line feed behind it. `@@` is an at sign, and `@l` switches real line feeds on and off.

### How WinCIM uses it

- **Get New Mail** asks for ten messages at a time, with fields 1Ch, until an answer is empty. It fetches a letter with 23 (fields 3F7h) and then 31 for each content, 1000 bytes at a time.
- **Sending:** 28, and 30 if needed. When 2D names a problem, WinCIM shows those recipients and sends nothing. A surcharge is shown first. Then 29, pieces of 508 bytes and the end, for each content.
- **Deleting** sends one 2B with action 4 for everything that was marked.

`cis_server` therefore checks every mailbox before it answers 2D. If a delivery fails after all, it says so with a NOTICE. This project's own client also asks 25, so that a letter stays in the Out-Basket when something went wrong.

## 6. The other services

`cis_server` has menus, a forum, CB lines, quotes, weather and news so that the other screens have something to show. **These use layouts of this project.** An original program would not understand them. The numbers of the requests are the ones in `CCT240C.DLL`:

| Protocol | Requests |
| --- | --- |
| Every one | `0D` GET_QUOTES, `12` GET_WEATHER, `18` GET_TICKERS, `1A` MD_SEARCH_MEMBERS, `1E` PROMPT_RESP |
| 1 DAP, menus and pages | `20` GET_CONFIG, `24` GET_PAGE, `25` GET_PAGE_REL, `26` GET_PAGE_COND, `2A` ARTICLE_READ, `2C` TOPIC_FIND, `2F` RECEIVE_FILE_OFFSET, `34` GET_EXPAND_MENU, `3C` DOCUMENT_SEARCH, `3F` READ_ABSTRACT, `40` GET_DB_CONFIG, `42` ACCESS_DB |
| 3 FAP, forums | `20` READ_CONFIG, `24` GET_BULLETIN_CONFIG, `2B` MSG_BODY_READ, `2C` READ_REPLIES, `30` MD_SEARCH, `33` MSG_SEARCH, `3C` GET_MSG_COUNTS, `3E` GET_INTERESTS, `44` READ_MESSAGE_HEADERS, `45` GET_MESSAGE_MAP, `48` READ_NEW_MSGS, `85` READ_FILE_DESC, `87` FIND_FILE, `8F` FILE_VIEW |
| 6 NSP, news | `20` GET_CONFIG, `22` AGREE, `23` GET_WIRE_INFO, `25` GET_FOLDER_OVERVIEW, `27` FOLDER_SEARCH, `2A` READ_STORY_HEADER, `2D` READ_STORY, `2F` DELETE_STORY, `32` ADD_FOLDER, `34` GET_FOLDER_INFO, `36` DELETE_FOLDER, `38` BULLETIN_READ |
| 10 DPP, dialog pages | `26` SEND_INTERACT_RESP, `28` EXPAND_LIST_OFFSET, `2A` SEND_EDIT, `2C` SEND_HELP, `30` RECEIVE_FILE_OFFSET, `32` SEND_GET_RESP, `35` SEND_EDITBOX |
| RTC, conferences and CB, inside the protocol that opened them | `CE` BROADCAST, `D1` CREATE_ROOM, `E6` GET_CONFIG, `E8` SET_NICKNAME, `EA` LEAVE_GROUP, `EB` JOIN_GROUP, `F1` SEARCH_USERS, `F6` SEND_TO_ROOM, `F7` SEND_TO_GROUP, `F8` SEND_TO_USER, `F9` ENABLE_EVENTS, `FA` IGNORE_USER, `FB` LISTEN, `FC` ADD_TO_GROUP |

`tools/hmi_calls.py WINCIM.EXE 3` prints every message of a protocol with its fields, which is how to begin with the next service.

## 7. `CONENCRYPT` and `CONDECRYPT`

The connection libraries hide credentials with this. It is not real encryption, and this project never saves passwords. The same in `CCTC230.DLL` (`seg20:0692`, `seg20:0700`, `seg20:0784`) and the 32-bit `cctn240c.dll` (`0x4DD78`):

- Blocks of 24 bytes, written as 48 hexadecimal capitals.
- The key is `F}G!m{6~c[u>:o]w+`, 17 bytes. Each byte is XORed with `key[i % 17] | 0x80`.

## 8. Graphics

- **RLE:** `ESC G M` (128 × 96) or `ESC G H` (256 × 192) begins a picture, `ESC G N` ends it. In between, each character is a run of up to 95 dots, 20h plus its length, black and white in turn.
- **GIF87a and GIF89a:** the pictures of WinCIM's Explore window (`0003101G.000`, `0003121G.000`) are ordinary GIF87a files with up to 256 colors.

## 9. Local files and the Go message

- **`GOCSERVE.EXE`** reads `[GO] Window` in `WIN.INI`, normally `cim:main`. When such a window exists, it posts message `7F0Dh` with a global atom that holds the service name. Otherwise it starts `[GO] Executable` with `+` and the name.
- **`CABINET.DAT` and `AKEYS.DAT`:** `CIM KEYFILE` and 1Ah, a LONG of flags, a LONG with the first free record or -1. Then records of 30 bytes: name (11), directory (11), 8 bytes that nobody here understands. The index files beside them (`FOLDER.IDX`, `CDATE.IDX`, `FILE.IDX`, `DSUBJECT.IDX`, `DNAME.IDX`, `EADDRESS.IDX`, `TYPE.IDX`) begin with 6 bytes and have pages of 1024.
- **`FAVORITE.DAT`:** BYTE 2, WORD number of entries. For each a BYTE of flags, a title, a WORD icon and a service. Texts begin with their length in a BYTE.
- **`QUOTES.DAT`:** BYTE 1, BYTE number of entries, then ticker symbols that begin with their length. The original file holds `hrb`.
