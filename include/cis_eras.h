#pragma once
#include <cstdint>
#include <cstddef>

namespace cis {

// Verified directly from retail Win16 CCTC230.DLL (DS:0x0B1A) and Win32 cctn240c.dll (0x4DD78)
constexpr const char* kConEncryptKey = "F}G!m{6~c[u>:o]w+";
constexpr size_t kConEncryptKeyLen = 17;
constexpr size_t kConEncryptBlockSize = 24;

// Verified from CCTC230.DLL (DS:0x0A28, DS:0x10B8) and cctn240c.dll (0x4DB3C, 0x4E748)
constexpr const char* kHmiLogonSwitch = ";HMI*PC3";
constexpr const char* kDefaultGatewayHost = "Gateway.CompuServe.com";
// WINCIM.EXE 2.0.1 (84:082D) and CCT240C.DLL (seg42:08EF), unless IPInboundPort names another one
constexpr uint16_t kDefaultWinCimPort = 4144;
constexpr uint8_t kDefaultConnectTimeoutSec = 20; // CCTC230.DLL seg41:05E1 (0x14)

// Verified from GOCSERVE.EXE (seg1:0x1564, DS:0x0056..0x0082)
constexpr uint32_t kWmCimGo = 0x7F0D;
constexpr const char* kWinCimMainClass = "cim:main";

// Verified from CompuServe 2000 cs.exe (0x00403018 & RT_STRING 3001..3003)
constexpr const char* kCs2000AppMutex = "_AOLStart_AppMutex";
constexpr const char* kCs2000TargetExe = "wcs2000.exe";
constexpr const char* kCs2000Section = "WCS2000";

// How the programs answer ESC I. The originals hold the first and the last one as a whole. WinCIM
// puts its own together (WINCIM.EXE 2.0.1, 12:1C70): name and version, then what it can do. LA and
// CO are the language and country preferences, AP stands there when it wants HMI, MS over WinSock,
// and GI1 has the colors and the size of the screen: here 256 colors on 640 by 480. The program of
// 2.6 is not in the archive we have, so its entry below shows what 2.5 says.
constexpr const char* kEscIdVidtexAppleII = "#AP2C4.1,XX,SS7G,CC,XX,GH,GM,PB,DT,CB"; // VIDTEX.II $49FD (1985)
constexpr const char* kEscIdWinCim14      = "#WinCIM:1.4:W,PB,CH1,DT,CA,GF,GJ,AP,GI1882801E0,+";
constexpr const char* kEscIdWinCim201     = "#WinCIM:2.0.1:W,PB,CH1,DT,CA,GF,GJ,GP,LA1,CO0,AP,MS,GI1882801E0,+";
constexpr const char* kEscIdWinCim25      = "#WinCIM:2.5:W,PB,CH1,DT,CA,GF,GJ,GP,LA1,CO0,AP,MS,GI1882801E0,+";
constexpr const char* kEscIdCsi301Term    = "#IBXVIS1,PB,DT,CA,GF";                  // TERMIN.DLL (1996)

// Filing Cabinet & Local Format Magics
constexpr const char* kCabinetMagic = "CIM KEYFILE\x1a";
constexpr size_t kCabinetMagicLen = 12;
constexpr size_t kCabinetHeaderSize = 20;
constexpr size_t kCabinetFolderRecordSize = 30;
constexpr size_t kCabinetIdxEmptySize = 1030;

struct EraDescriptor {
    int id;
    const char* code;
    const char* name;
    int year;
    const char* platform;
    const char* esc_id;
    const char* protocol;
};

constexpr EraDescriptor kCompuServeEras[] = {
    { 1985, "vidtex41", "CompuServe VIDTEX v4.1",      1985, "Apple II ProDOS (6502)",    kEscIdVidtexAppleII, "VIDTEX / RLE / B Protocol" },
    { 1995, "wincim14", "WinCIM 1.4",                  1995, "Windows 3.1 (Win16 NE)",    kEscIdWinCim14,      "HMI + B+ + GIF87a" },
    { 1995, "wincim20", "WinCIM 2.0.1",                1995, "Windows 3.1/95 (Win16 NE)", kEscIdWinCim201,     "HMI + B+ + Winsock" },
    { 1996, "csi301",   "CompuServe 3.0.1 (CSi 3.0)",  1996, "Windows 95/NT (Win32 PE)",  kEscIdCsi301Term,    "CCTN240C HMI + B+ + Plugins" },
    { 1998, "cs26",     "CompuServe 2.6 (Win16 Peak)", 1998, "Windows 3.1 (Win16 NE)",    kEscIdWinCim25,      "CCT240C Full 7-CAP HMI" },
    { 1999, "cs2000",   "CompuServe 2000 v5.0",        1999, "Windows 95/98 (Win32 PE)",  kEscIdCsi301Term,    "AOL P3 / FDO Bridge" },
};

} // namespace cis
