// Win32 fixture for the named WinCIM resources and custom ribbon rules.
// No registry writes or original artwork.
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include "service_catalog.h"

namespace {
using namespace classic;
constexpr int browserButton=409;
constexpr int ribbonIds[]={Help,Places,Find,Home,Go,Stocks,Forecast,Inbox,Outbox,Cabinet,browserButton,Addresses,Quit};
HICON extraIcons[16]{};
#include "wincim_options.h"
void check(bool ok,int line) {
    if (!ok) {
        std::fprintf(stderr,"WinCIM preference check failed at line %d\n",line);
        std::exit(1);
    }
}
#define CHECK(expr) check((expr),__LINE__)
}

int main() {
    HINSTANCE instance=GetModuleHandleA(nullptr);
    for (auto name:{"GENERALPREFS","SETFUNCTIONKEYS","SETFONTS","TERMINAL_QUERY","TERMPREFS",
                    "CHANGERIBBON","INBASKET","OUTBASKET","GOTOBOX","FAVORITEPLACES",
                    "ENSPREFS","HEADLINENEWS","SELECTFOLDER","ENSTOOLS","SEARCHFOLDER",
                    "CLEARFOLDER","STORYLIST","STORYBOX","FCSTORYBOX","PREVIEWBOX",
                    "MARKEDSTORIES","MARKEDPREVIEW"})
        CHECK(FindResourceA(instance,name,MAKEINTRESOURCEA(5))!=nullptr);
    using namespace prefs;
    CHECK(current.valid());
    for (int i=0;i<slotCount;++i) {
        CHECK(command(firstButton+i)==ribbonIds[i+1]);
        CHECK(image(firstButton+i)==ribbonIds[i+1]);
    }
    CHECK(command(Help)==Help && command(Quit)==Quit && command(Addresses)==Addresses);
    CHECK(current.ribbon.conflict(1,0)==0 && current.ribbon.conflict(0,0)==-1);
    current.ribbon.action[0]=1;
    CHECK(!current.valid());
    current.ribbon.action[0]=slotCount;
    current.ribbon.icon[0]=1;
    CHECK(current.valid() && image(firstButton)==Find && command(firstButton)==Chat);
    current.ribbon.icon[0]=slotCount+15;
    CHECK(current.valid() && !extra(firstButton) && image(firstButton)==Places);
    current.ribbon.icon[0]++;
    CHECK(!current.valid());
    current=Data{};
    current.sort=last;
    current.set(maximize,true);
    current.set(explore,false);
    CHECK(current.valid() && current.has(maximize) && !current.has(explore) && current.has(hints));
    current.lines=1000;
    CHECK(!current.valid());
    current=Data{};
    current.fonts[console].lfFaceName[LF_FACESIZE-1]='x';
    CHECK(!current.valid());
    std::puts("WinCIM named templates, profile validation and ribbon checks passed");
}
