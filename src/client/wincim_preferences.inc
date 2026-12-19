// Preferences use working copies until the outer dialog is accepted.
namespace prefs {
struct Edit {
    Data value=current;
    Keys mapping=keys;
};
void explain(HWND h,const char* note) {
    MessageBoxA(h,note,"WinCIM Preferences",MB_OK|MB_ICONINFORMATION);
}
INT_PTR CALLBACK keysProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& copy=mail::state<Keys>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        for (int i=0;i<10;++i) {
            SendDlgItemMessageA(h,220+i,EM_SETLIMITTEXT,8,0);
            SendDlgItemMessageA(h,200+i,EM_SETLIMITTEXT,80,0);
            mail::text(h,220+i,copy.label[i]);
            mail::text(h,200+i,copy.definition[i]);
        }
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case IDOK:
        for (int i=0;i<10;++i) {
            copy.label[i]=input(GetDlgItem(h,220+i));
            copy.definition[i]=input(GetDlgItem(h,200+i));
        }
        EndDialog(h,IDOK); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    case 3:
        explain(h,"Type a label and up to 80 characters. In Terminal Emulation, press Alt and the number "
                  "or click the button. End with ^M to submit a local command such as GO WEATHER^M. "
                  "Definitions last for this session. Use sample text only.");
        return TRUE;
    }
    return FALSE;
}
INT_PTR CALLBACK fontProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& copy=mail::state<Data>(h,msg,lp);
    if (msg==WM_INITDIALOG) { CheckRadioButton(h,411,417,411); return TRUE; }
    if (LOWORD(wp)==IDCANCEL) { EndDialog(h,IDCANCEL); return TRUE; }
    if (LOWORD(wp)==3) {
        explain(h,"Choose a type of text and Select to change its font. Defaults restores the original preview "
                  "fonts. Confirm General Preferences to apply. Large fonts may not fit classic dialog sizes.");
        return TRUE;
    }
    if (LOWORD(wp)==418) {
        for (auto& font:copy.fonts) font={};
        EndDialog(h,IDOK);
        return TRUE;
    }
    if (LOWORD(wp)!=IDOK) return FALSE;
    int role=0;
    while (role<fontCount && !IsDlgButtonChecked(h,411+role)) ++role;
    if (role==fontCount) return TRUE;
    bool mono=role==listFixed || role==editFixed || role==console;
    LOGFONTA choice=copy.fonts[role];
    if (!choice.lfFaceName[0]) GetObjectA(mono?g_app.hFontMonoS:g_app.hFontUi,sizeof choice,&choice);
    CHOOSEFONTA picker{};
    picker.lStructSize=sizeof picker;
    picker.hwndOwner=h;
    picker.lpLogFont=&choice;
    picker.Flags=CF_SCREENFONTS|CF_INITTOLOGFONTSTRUCT|CF_LIMITSIZE|CF_NOVERTFONTS|(mono?CF_FIXEDPITCHONLY:0);
    picker.nSizeMin=6; picker.nSizeMax=24;
    if (ChooseFontA(&picker)) {
        copy.fonts[role]=choice;
        EndDialog(h,IDOK);
    }
    return TRUE;
}
INT_PTR CALLBACK generalProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& copy=mail::state<Edit>(h,msg,lp);
    constexpr struct { int id; Flag flag; } toggles[]={
        {401,explore},{402,favorite},{101,prompt},{110,maximize},{400,hints}
    };
    if (msg==WM_INITDIALOG) {
        for (auto item:toggles) CheckDlgButton(h,item.id,copy.value.has(item.flag)?BST_CHECKED:BST_UNCHECKED);
        CheckRadioButton(h,405,408,copy.value.sort);
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case 404: mail::dialog(h,"SETFUNCTIONKEYS",keysProc,copy.mapping); return TRUE;
    case 410: mail::dialog(h,"SETFONTS",fontProc,copy.value); return TRUE;
    case IDOK:
        for (auto item:toggles) copy.value.set(item.flag,IsDlgButtonChecked(h,item.id)==BST_CHECKED);
        for (int i=405;i<=408;++i) if (IsDlgButtonChecked(h,i)) copy.value.sort=i;
        EndDialog(h,IDOK); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    case 3:
        explain(h,"Initial Desktop and Keep Window Maximized apply on the next launch. None restores "
                  "the order favorites were added. Unsent message reminders apply on exit. Function keys "
                  "last for this session. Other settings are saved in this Windows profile.");
        return TRUE;
    }
    return FALSE;
}
INT_PTR CALLBACK terminalProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg!=WM_INITDIALOG && msg!=WM_COMMAND) return FALSE;
    auto& copy=mail::state<Data>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        if (GetDlgItem(h,501)) {
            SendDlgItemMessageA(h,501,EM_SETLIMITTEXT,3,0);
            SetDlgItemInt(h,501,copy.lines,FALSE);
            CheckDlgButton(h,502,copy.has(strip)?BST_CHECKED:BST_UNCHECKED);
        }
        return TRUE;
    }
    switch (LOWORD(wp)) {
    case IDOK:
        if (GetDlgItem(h,501)) {
            BOOL valid=FALSE;
            UINT lines=GetDlgItemInt(h,501,&valid,FALSE);
            if (!valid || !lines || lines>999) {
                explain(h,"Enter a buffer size from 1 through 999 lines.");
                SetFocus(GetDlgItem(h,501));
                return TRUE;
            }
            copy.lines=lines;
            copy.set(strip,IsDlgButtonChecked(h,502)==BST_CHECKED);
        }
        EndDialog(h,IDOK); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    case 3:
        explain(h,"Connect opens the local TOP menu. No modem or sign-in is used. Buffer size limits the "
                  "number of captured lines. Strip High Bit keeps the low seven bits of each incoming byte.");
        return TRUE;
    }
    return FALSE;
}

struct Layout {
    Ribbon choices=current.ribbon;
    HICON icons[16]{};
    ~Layout() { for (auto icon:icons) if (icon) DestroyIcon(icon); }
    HICON library(int i) const { return icons[0]?icons[i]:extraIcons[i]; }
};
void renderIcon(const DRAWITEMSTRUCT& d,Layout& draft) {
    bool list=d.CtlID==123;
    int slot=int(d.CtlID)-101;
    int index=list?static_cast<int>(d.itemID):draft.choices.icon[slot];
    if (index<0 || index>=slotCount+16) return;
    HDC dc=d.hDC;
    RECT r=d.rcItem;
    bool pressed=(d.itemState&ODS_SELECTED)!=0;
    FillRect(dc,&r,GetSysColorBrush(list?(pressed?COLOR_HIGHLIGHT:COLOR_WINDOW):COLOR_BTNFACE));
    if (!list) DrawEdge(dc,&r,pressed?EDGE_SUNKEN:EDGE_RAISED,BF_RECT|BF_ADJUST);
    int size=std::min(32L,std::min(r.right-r.left,r.bottom-r.top)-2);
    int x=(r.left+r.right-size)/2,y=(r.top+r.bottom-size)/2;
    if (pressed && !list) { ++x; ++y; }
    HICON icon=index>=slotCount?draft.library(index-slotCount):ribbonIcons[index+1];
    if (icon) DrawIconEx(dc,x,y,icon,size,size,0,nullptr,DI_NORMAL);
    else {
        int id=ribbonIds[(index>=slotCount?slot:index)+1];
        emblem(dc,id==Home?Go:id==Go?Start:id==browserButton?Internet:id,x,y,size,size);
    }
    if (d.itemState&ODS_FOCUS) DrawFocusRect(dc,&r);
}
void fillIcons(HWND h,Layout& draft,int selected) {
    HWND w=GetDlgItem(h,123);
    SendMessageA(w,LB_RESETCONTENT,0,0);
    RECT area{}; GetClientRect(w,&area);
    SendMessageA(w,LB_SETCOLUMNWIDTH,std::max(1L,area.right/4),0);
    int count=slotCount+(draft.library(0)?16:0);
    for (int i=0;i<count;++i) SendMessageA(w,LB_ADDSTRING,0,i);
    GetClientRect(w,&area); // Account for the horizontal scroll bar.
    SendMessageA(w,LB_SETITEMHEIGHT,0,std::max(1L,area.bottom));
    mail::select(h,123,selected);
    SendMessageA(w,LB_SETTOPINDEX,selected,0);
}
void browseIcons(HWND h,Layout& draft) {
    wchar_t file[MAX_PATH]{};
    OPENFILENAMEW picker{};
    picker.lStructSize=sizeof picker;
    picker.hwndOwner=h;
    picker.lpstrTitle=L"Open Icon File";
    picker.lpstrFilter=L"WinCIM 2.0.1 icon library\0CIMICONS.DLL\0";
    picker.lpstrFile=file; picker.nMaxFile=MAX_PATH;
    picker.Flags=OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_EXPLORER;
    if (!GetOpenFileNameW(&picker)) return;
    art_setup::Source source{L"CIMICONS.DLL",L"*.dll",
        [](const std::wstring& p){return validateFile(p,15904,libraryDigest);}};
    if (!art_setup::detail::matches(source,file) || !importLibrary(file,draft.icons)) {
        explain(h,"Choose the matching WinCIM 2.0.1 CIMICONS.DLL on a local drive.");
        return;
    }
    fillIcons(h,draft,slotCount);
}
INT_PTR CALLBACK ribbonProc(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
    if (msg==WM_MEASUREITEM && wp==123) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(lp)->itemHeight=34;
        return TRUE;
    }
    if (msg!=WM_INITDIALOG && !GetWindowLongPtrA(h,DWLP_USER)) return FALSE;
    auto& draft=mail::state<Layout>(h,msg,lp);
    if (msg==WM_INITDIALOG) {
        fillIcons(h,draft,0);
        for (auto& item:actions) mail::add(h,125,item.name);
        mail::select(h,125,0);
        SetFocus(GetDlgItem(h,123));
        return FALSE;
    }
    if (msg==WM_DRAWITEM) {
        if (wp==123 || (wp>=101 && wp<=110)) renderIcon(*reinterpret_cast<DRAWITEMSTRUCT*>(lp),draft);
        return TRUE;
    }
    if (msg!=WM_COMMAND) return FALSE;
    int id=LOWORD(wp);
    if (id>=101 && id<=110) {
        int index=id-101, activity=mail::selected(h,125), image=mail::selected(h,123);
        if (activity<0 || image<0) return TRUE;
        int other=draft.choices.conflict(index,activity);
        if (other>=0) {
            std::string note="The selected activity is already associated with button "+std::to_string(other+1)+
                             ". Select a different activity.";
            MessageBoxA(h,note.c_str(),"Customize Ribbon",MB_OK|MB_ICONINFORMATION);
        } else {
            draft.choices.icon[index]=image;
            draft.choices.action[index]=activity;
            InvalidateRect(GetDlgItem(h,id),nullptr,TRUE);
        }
        return TRUE;
    }
    switch (id) {
    case 126:
        draft.choices=Ribbon{};
        mail::select(h,123,0); mail::select(h,125,0);
        for (int i=101;i<=110;++i) InvalidateRect(GetDlgItem(h,i),nullptr,TRUE);
        return TRUE;
    case IDOK: EndDialog(h,IDOK); return TRUE;
    case IDCANCEL: EndDialog(h,IDCANCEL); return TRUE;
    case 3:
        explain(h,"Select an icon and an activity, then click a button in the top row. Icons may repeat. "
                  "Each activity can be assigned once. Browse adds CIMICONS.DLL for this session. "
                  "Choose it in Help > Artwork for future launches.");
        return TRUE;
    }
    return FALSE;
}
void applyRibbon() {
    for (int i=0;i<slotCount;++i) {
        HWND b=GetDlgItem(g_app.hwndMain,firstButton+i);
        auto name=actions[current.ribbon.action[i]].name;
        SetWindowTextA(b,name);
        TOOLINFOA tool{}; tool.cbSize=sizeof tool;
        tool.uFlags=TTF_SUBCLASS|TTF_IDISHWND; tool.hwnd=g_app.hwndMain;
        tool.uId=reinterpret_cast<UINT_PTR>(b); tool.lpszText=const_cast<char*>(name);
        SendMessageA(tips,TTM_UPDATETIPTEXTA,0,reinterpret_cast<LPARAM>(&tool));
        InvalidateRect(b,nullptr,TRUE);
    }
    SendMessageA(tips,TTM_ACTIVATE,current.has(hints),0);
}

void updateTerminal();
void applyFonts() {
    HFONT old[fontCount]{};
    for (int i=0;i<fontCount;++i) {
        old[i]=handles[i];
        handles[i]=current.fonts[i].lfFaceName[0]?CreateFontIndirectA(&current.fonts[i]):nullptr;
    }
    for (HWND p=GetWindow(workspace,GW_CHILD);p;p=GetWindow(p,GW_HWNDNEXT)) {
        setFont(GetDlgItem(p,items),listFixed,g_app.hFontUi);
        setFont(GetDlgItem(p,detail),fixedWidth?editFixed:edit,fixedWidth?g_app.hFontMonoS:g_app.hFontUi);
    }
    updateTerminal();
    for (auto handle:old) if (handle) DeleteObject(handle);
}
void open(int id) {
    HWND owner=g_app.hwndMain;
    if (id==customize) {
        Layout draft;
        if (mail::dialog(owner,"CHANGERIBBON",ribbonProc,draft)!=IDOK) return;
        current.ribbon=draft.choices;
        if (draft.icons[0]) std::swap(draft.icons,extraIcons);
        applyRibbon();
    } else if (id==general) {
        Edit copy;
        if (mail::dialog(owner,"GENERALPREFS",generalProc,copy)!=IDOK) return;
        current=copy.value;
        keys=copy.mapping;
        applyRibbon();
        applyFonts();
    } else if (id==termSettings) {
        Data copy=current;
        if (mail::dialog(owner,"TERMPREFS",terminalProc,copy)!=IDOK) return;
        current=copy;
        updateTerminal();
    } else if (id==setKeys) {
        if (mail::dialog(owner,"SETFUNCTIONKEYS",keysProc,keys)==IDOK) updateTerminal();
        return;
    }
    save(owner);
}
} // namespace prefs
