#pragma once
// Small illustrations composed at run time. No bitmaps or fonts from the clients.
namespace classic {
constexpr COLORREF ink = RGB(8, 10, 43), white = RGB(255,255,255), gold = RGB(255,224,42);
constexpr COLORREF blue = RGB(27,83,211), cyan = RGB(89,221,255), red = RGB(231,36,41);
constexpr COLORREF green = RGB(32,177,70), navy = RGB(10,20,108), silver = RGB(195,195,195);

inline void caption(HDC dc, RECT r, const char* text, HFONT font, COLORREF fg,
                    UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX) {
    auto old = SelectObject(dc, font);
    SetTextColor(dc, fg);
    SetBkMode(dc, TRANSPARENT);
    DrawTextA(dc, text, -1, &r, fmt);
    SelectObject(dc, old);
}
inline void wash(HDC dc, RECT r, COLORREF from, COLORREF to) {
    int n = std::max(1L, r.bottom - r.top - 1);
    for (int i = 0; i <= n; ++i) {
        auto mix = [=](int a, int b) { return a + (b-a)*i/n; };
        SetDCBrushColor(dc, RGB(mix(GetRValue(from),GetRValue(to)),
                                mix(GetGValue(from),GetGValue(to)),
                                mix(GetBValue(from),GetBValue(to))));
        RECT row{r.left,r.top+i,r.right,r.top+i+1};
        FillRect(dc, &row, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
}

inline void emblem(HDC dc, int id, int x, int y, int w, int h) {
    // 48 x 40 design grid, independently scaled for the ribbon and the tiles.
    int save = SaveDC(dc);
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, 48,40,nullptr);
    SetViewportExtEx(dc,w,h,nullptr);
    SetViewportOrgEx(dc,x,y,nullptr);
    SelectObject(dc,GetStockObject(DC_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCPenColor(dc,ink);
    auto box = [&](int l,int t,int r,int b,COLORREF c) {
        SetDCBrushColor(dc,c); Rectangle(dc,l,t,r,b);
    };
    auto oval = [&](int l,int t,int r,int b,COLORREF c) {
        SetDCBrushColor(dc,c); Ellipse(dc,l,t,r,b);
    };
    auto shape = [&](COLORREF c, std::initializer_list<POINT> pts) {
        SetDCBrushColor(dc,c); Polygon(dc,pts.begin(),static_cast<int>(pts.size()));
    };
    auto line = [&](int l,int t,int r,int b) { MoveToEx(dc,l,t,nullptr); LineTo(dc,r,b); };
    auto globe = [&]() {
        oval(7,3,42,37,blue);
        shape(green,{{11,11},{19,5},{31,6},{23,15},{16,15},{21,20},{15,22},{9,16}});
        shape(green,{{33,13},{40,17},{38,26},{32,31},{31,24},{26,22}});
        shape(green,{{16,24},{25,26},{20,35},{16,30}});
        SetDCPenColor(dc,white); line(13,11,18,7); SetDCPenColor(dc,ink);
    };
    switch (id) {
    case Category: case Forecast:
        for(int a=-1;a<=1;++a) { line(15,13,15+14*a,1); line(15,13,15+14*a,25); }
        line(1,13,30,13); oval(6,4,25,23,gold);
        oval(16,10,36,26,white); oval(7,15,29,28,white); oval(23,16,43,28,white);
        if (id==Forecast) { for(int k=0;k<4;++k) line(14+k*7,30,10+k*7,38); break; }
        box(15,18,46,39,RGB(255,247,206)); box(18,21,43,25,ink);
        box(18,27,28,36,silver); for(int i=27;i<37;i+=3) line(30,i,43,i); break;
    case Media: case News:
        shape(gold,{{22,3},{45,9},{38,37},{16,32}});
        oval(25,10,40,26,cyan); line(25,28,37,31);
        shape(white,{{2,7},{26,2},{31,34},{7,38}});
        shape(red,{{2,7},{26,2},{27,10},{3,15}});
        oval(11,15,21,25,silver); shape(blue,{{9,30},{13,24},{20,23},{24,28}});
        line(10,34,26,31); break;
    case Home: case Computing: case Graphic:
        box(8,2,39,27,gold); box(11,5,35,23,ink); box(13,6,34,21,cyan);
        line(14,12,19,7); line(18,12,23,7); box(15,26,30,30,gold);
        shape(gold,{{7,29},{32,29},{36,37},{2,37}});
        for(int i=9;i<=27;i+=4) line(i,30,i-1,36);
        line(7,33,32,33); line(38,18,45,23); line(45,23,42,33); oval(38,30,47,39,white); break;
    case Internet: case Go: case MainMenu: case Channels:
        globe();
        SetDCPenColor(dc,red); MoveToEx(dc,6,18,nullptr);
        LineTo(dc,2,26); LineTo(dc,7,29); LineTo(dc,30,21); LineTo(dc,46,12); LineTo(dc,40,9);
        line(7,30,30,22); line(30,22,46,13); break;
    case Education: case Addresses:
        box(22,3,46,29,RGB(26,71,44)); SetDCPenColor(dc,white);
        line(29,15,39,15); line(34,10,34,21); SetDCPenColor(dc,ink);
        for (int i=0;i<4;i++) { box(2+i*5,10-i%2*5,8+i*5,35,i==0?red:i==1?gold:i==2?green:blue);
            line(3+i*5,29,7+i*5,29); }
        oval(23,26,43,36,red); line(33,28,38,21); break;
    case Sports:
        oval(2,2,33,33,RGB(255,133,15)); Arc(dc,-13,5,15,31,4,31,1,2);
        Arc(dc,21,3,46,28,31,1,30,29); line(3,15,32,18); line(15,3,20,32);
        oval(20,11,47,38,white); shape(ink,{{28,22},{34,18},{39,22},{37,28},{30,28}});
        line(34,20,35,12); line(30,28,25,34); line(37,28,42,34); line(20,21,30,23); line(39,23,47,19); break;
    case Professional:
        box(22,6,26,36,gold); box(13,34,35,38,gold); oval(20,1,28,9,gold); box(8,9,41,12,gold);
        for(int p : {10,38}) { line(p,12,p-8,26); line(p,12,p+8,26);
            shape(gold,{{p-8,26},{p+8,26},{p+3,31},{p-3,31}}); } break;
    case Stocks: case Finance:
        box(4,4,39,28,white); box(7,15,14,26,red); box(17,11,24,26,blue); box(27,7,34,26,green);
        shape(green,{{11,23},{42,18},{46,33},{15,38}}); oval(23,22,35,34,gold);
        line(29,24,29,33); break;
    case Leisure:
        box(8,15,39,36,RGB(255,246,160)); shape(red,{{2,18},{23,1},{46,18},{37,18},{23,9},{10,19}});
        box(13,21,22,30,cyan); box(26,20,35,36,RGB(158,77,15)); line(17,21,17,29);
        oval(1,26,13,38,green); oval(36,26,47,38,green); break;
    case Entertainment: case Chat: case Forums:
        for (int p : {23,3}) {
            int t=p==3?11:2;
            shape(p==3?cyan:RGB(251,68,151),{{p,t},{p+10,t+3},{p+22,t},{p+19,t+19},{p+11,t+26},{p+4,t+20}});
            oval(p+4,t+7,p+9,t+11,ink); oval(p+13,t+7,p+18,t+11,ink);
            line(p+6,t+16,p+11,t+(p==3?20:14)); line(p+11,t+(p==3?20:14),p+16,t+16);
        } break;
    case Travel:
        shape(white,{{22,4},{22,29},{4,29}}); shape(gold,{{25,9},{42,26},{25,26}});
        shape(red,{{3,30},{46,30},{39,37},{10,37}}); line(22,2,22,31);
        SetDCPenColor(dc,blue); line(2,38,46,38); break;
    case Shopping:
        box(14,6,25,25,red); box(27,2,37,26,gold); line(1,4,7,5); line(7,4,12,31); line(12,31,40,31);
        shape(cyan,{{8,12},{46,12},{41,27},{12,27}});
        for(int k=15;k<42;k+=6) line(k,12,k,27);
        line(10,20,44,20); oval(12,31,20,39,ink); oval(32,31,40,39,ink); break;
    case Find:
        shape(red,{{19,23},{24,27},{9,39},{4,36}}); oval(13,1,45,31,white); oval(16,4,42,28,cyan);
        SetDCPenColor(dc,white); line(20,14,29,7); line(22,17,31,10); break;
    case Places: case Tasks:
        box(6,2,43,39,RGB(255,255,160)); box(7,3,42,11,blue);
        for (int t : {15,23,31}) { line(11,t,15,t+3); line(15,t+3,20,t-3); box(21,t,38,t+3,ink); } break;
    case Start:
        box(13,1,35,40,ink);
        for(int i=0;i<3;++i) oval(18,3+i*12,30,14+i*12,i==0?red:i==1?gold:green);
        break;
    case Inbox: case Outbox: case Write:
        box(3,9,45,33,white); line(3,9,24,23); line(24,23,45,9);
        line(4,31,17,19); line(31,19,44,31);
        if (id==Outbox) shape(green,{{20,15},{24,10},{24,5},{33,5},{33,1},{43,7},{33,13},{33,9},{26,9}});
        else box(31,11,40,17,red);
        break;
    case Cabinet:
        box(8,2,40,39,gold);
        for(int y0 : {5,21}) { box(11,y0,37,y0+14,RGB(255,248,180)); box(19,y0+4,29,y0+8,silver); } break;
    case Quit:
        box(4,19,44,38,silver); box(8,22,40,35,white);
        shape(green,{{10,16},{24,1},{38,16},{29,16},{29,29},{19,29},{19,16}}); break;
    default:
        oval(5,1,43,39,gold); box(21,29,27,35,ink);
        shape(ink,{{13,15},{14,9},{20,5},{29,5},{35,11},{35,17},{27,23},{27,26},{21,26},{21,20},{29,14},{26,10},{21,10},{18,15}});
    }
    RestoreDC(dc,save);
}
} // namespace classic
