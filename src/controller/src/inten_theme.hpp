#pragma once

// INTEN II — shared native presentation primitives. No capture/backend dependency.
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <oleacc.h>
#include <string>
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <cmath>
#include <vector>
#include <uxtheme.h>
#include <utility>

namespace fyxcam::controller::inten {

inline constexpr COLORREF blackheart = RGB(10,10,13);
inline constexpr COLORREF rebel = RGB(169,16,46);
inline constexpr COLORREF bloodglass = RGB(98,12,31);
inline constexpr COLORREF relic = RGB(206,175,125);
inline constexpr COLORREF flare = RGB(255,226,172);
inline constexpr COLORREF ivory = RGB(249,244,237);
inline constexpr COLORREF drag_tint = RGB(126,20,40);
inline constexpr COLORREF rogue = RGB(255,91,111);
inline constexpr COLORREF panel = RGB(25,25,29);
inline constexpr COLORREF field = RGB(14,14,18);
inline constexpr COLORREF seam = RGB(63,62,67);
inline constexpr COLORREF ash = RGB(192,188,187);
inline constexpr COLORREF dim = RGB(166,162,164);
inline constexpr COLORREF offline = RGB(167,163,163);
inline constexpr COLORREF danger = RGB(255,144,149);

inline bool motion_enabled() {
    BOOL enabled = FALSE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0) && enabled;
}

// Buffer only the invalid rectangle. Buffered Paint keeps reusable bitmaps per thread.
struct Buffer {
    HDC dc;
    HPAINTBUFFER handle;
    Buffer(HDC target, const RECT& area) {
        handle=BeginBufferedPaint(target,&area,BPBF_COMPATIBLEBITMAP,nullptr,&dc);
        if (!handle) dc=target;
    }
    void finish() { if (handle) EndBufferedPaint(handle,TRUE); handle=nullptr; }
    ~Buffer() { finish(); }
    Buffer(const Buffer&)=delete;
    Buffer& operator=(const Buffer&)=delete;
};

inline int px(int logical, UINT dpi) { return MulDiv(logical, static_cast<int>(dpi), 96); }
inline RECT rect(int x, int y, int w, int h, UINT dpi) {
    return {px(x, dpi), px(y, dpi), px(x+w, dpi), px(y+h, dpi)};
}

inline HBRUSH background_brush() { static HBRUSH b = CreateSolidBrush(blackheart); return b; }
inline HBRUSH panel_brush() { static HBRUSH b = CreateSolidBrush(panel); return b; }
inline HBRUSH field_brush() { static HBRUSH b = CreateSolidBrush(field); return b; }

inline void fill(HDC dc, const RECT& r, COLORREF color) {
    auto old=SetDCBrushColor(dc,color);
    FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetDCBrushColor(dc,old);
}
inline void border(HDC dc, const RECT& r, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FrameRect(dc, &r, brush);
    DeleteObject(brush);
}
inline void line(HDC dc, int x1, int y1, int x2, int y2, COLORREF color, int width = 1) {
    HPEN pen = CreatePen(PS_SOLID, width, color);
    HGDIOBJ old = SelectObject(dc, pen);
    MoveToEx(dc, x1, y1, nullptr);
    LineTo(dc, x2, y2);
    SelectObject(dc, old);
    DeleteObject(pen);
}
inline void polygon(HDC dc, const POINT* pts, int count, COLORREF bg, COLORREF stroke) {
    HPEN pen = CreatePen(PS_SOLID, 1, stroke);
    HBRUSH brush = CreateSolidBrush(bg);
    HGDIOBJ old_pen = SelectObject(dc, pen), old_brush = SelectObject(dc, brush);
    Polygon(dc, pts, count);
    SelectObject(dc, old_pen); SelectObject(dc, old_brush);
    DeleteObject(pen); DeleteObject(brush);
}
// INTEN SURFACES: cached, deterministic native GDI materials. Texture is
// presentation-only; text, focus/semantic indicators and captured pixels stay crisp.
enum class Material { obsidian, graphite, felt };

inline COLORREF shade(COLORREF base, int light) {
    auto channel=[&](int c){return std::clamp(c+light,0,255);};
    return RGB(channel(GetRValue(base)),channel(GetGValue(base)),channel(GetBValue(base)));
}
inline std::uint32_t grain_hash(unsigned x,unsigned y) {
    std::uint32_t n=x*0x9e3779b9u ^ y*0x85ebca6bu;
    n=(n^(n>>16))*0x7feb352du; n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
inline constexpr int material_size=256;
// Two oblique families of short filaments, with irregular dye and broken highlights.
// Sampling in device pixels retains the nap on high-density displays.
inline int nap(unsigned x,unsigned y) {
    auto thread=[](unsigned u,unsigned v) {
        const auto seed=grain_hash(u>>3,v);
        return int((seed>>8)%13)-6 + ((seed&31)==1 ? 10 : 0);
    };
    return thread(x,y+(x>>1))+thread(y,x-(y>>2))/2+int(grain_hash(x,y)%7)-3;
}
inline int material_light(Material kind,int x,int y) {
    const int grain=int(grain_hash(x,y)%7)-3;
    switch(kind) {
    case Material::felt: return nap(x,y);
    case Material::graphite: return grain/3;
    default: return grain/3;
    }
}

inline BITMAPINFO material_info(int width,int height) {
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;
    info.bmiHeader.biHeight=-height;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    info.bmiHeader.biCompression=BI_RGB;
    return info;
}
inline std::uint32_t dib_pixel(COLORREF color) {
    return (static_cast<std::uint32_t>(GetRValue(color))<<16) |
           (static_cast<std::uint32_t>(GetGValue(color))<<8) | GetBValue(color);
}
struct MaterialCache {
    std::map<std::pair<COLORREF,Material>,HBRUSH> brushes;
    ~MaterialCache(){for(const auto& entry:brushes) if(entry.second) DeleteObject(entry.second);}
    HBRUSH brush(COLORREF base,Material kind) {
        const auto key=std::make_pair(base,kind);
        if(const auto it=brushes.find(key);it!=brushes.end()) return it->second;
        auto info=material_info(material_size,material_size);
        void* storage=nullptr;
        HBITMAP bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&storage,nullptr,0);
        HBRUSH result=nullptr;
        if(bitmap && storage) {
            auto* pixels=static_cast<std::uint32_t*>(storage);
            for(int y=0;y<material_size;++y)
                for(int x=0;x<material_size;++x)
                    pixels[y*material_size+x]=dib_pixel(shade(base,material_light(kind,x,y)));
            result=CreatePatternBrush(bitmap);
        }
        if(bitmap) DeleteObject(bitmap);
        brushes.emplace(key,result);
        return result;
    }
};
inline void material_fill(HDC dc, const RECT& r, COLORREF color, Material kind) {
    if(r.right<=r.left || r.bottom<=r.top) return;
    static MaterialCache cache;
    HBRUSH brush=cache.brush(color,kind);
    if(!brush) { fill(dc,r,color); return; }
    POINT origin{};
    SetBrushOrgEx(dc,r.left,r.top,&origin);
    FillRect(dc,&r,brush);
    SetBrushOrgEx(dc,origin.x,origin.y,nullptr);
}
// Cached swatches for the fascia and popup headers. Keep the working set bounded
// during interactive resizing. Generate at actual resolution without stretching.
inline void material_banner(HDC dc,const RECT& r) {
    const int w=r.right-r.left,h=r.bottom-r.top;
    if (w<=0 || h<=0 || !RectVisible(dc,&r)) return;
    struct Swatch { int w=0,h=0; std::vector<std::uint32_t> pixels; };
    static Swatch cache[2];
    auto& tile=cache[w>860];
    if (tile.w!=w || tile.h!=h) {
        tile.w=w; tile.h=h; tile.pixels.resize(size_t(w)*h);
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
            const double v=double(y)/h,u=(x+0.65*y)/w;
            const double a=u-0.18,b=u-0.66;
            const int red=int(67+73/(1+30*a*a)+28/(1+120*b*b)-26*v*v);
            const int grain=nap(x,y);
            tile.pixels[y*w+x]=dib_pixel(RGB(red+grain, std::max(2,red/11+grain/2),red/4+grain/2));
        }
    }
    const auto info=material_info(w,h);
    SetDIBitsToDevice(dc,r.left,r.top,w,h,0,0,0,h,tile.pixels.data(),&info,DIB_RGB_COLORS);
    line(dc,r.left,r.top,r.right,r.top,RGB(167,54,69));
    line(dc,r.left,r.bottom-2,r.right,r.bottom-2,RGB(44,5,14));
    line(dc,r.left,r.bottom-1,r.right,r.bottom-1,relic);
}

inline void clipped_panel(HDC dc, RECT r, COLORREF bg, COLORREF stroke, int radius) {
    if (!RectVisible(dc,&r)) return;
    const bool cloth=bg==bloodglass || bg==drag_tint || (GetRValue(bg)>=150 && GetGValue(bg)<80);
    const int saved=SaveDC(dc);
    auto mask=CreateRoundRectRgn(r.left,r.top,r.right+1,r.bottom+1,radius*2,radius*2);
    if (saved && mask) ExtSelectClipRgn(dc,mask,RGN_AND);
    if (cloth) material_fill(dc,r,bg,Material::felt);
    else fill(dc,r,bg);
    // Restrained top light falls away to a solid neutral so native labels blend.
    const int h=std::min<int>(r.bottom-r.top,72);
    if (!cloth && bg!=blackheart && bg!=field) {
        auto brush=static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        for (int y=1;y<h;y++) {
            const int light=14*(h-y)*(h-y)/(h*h);
            if (!light) break;
            SetDCBrushColor(dc,shade(bg,light));
            RECT band{r.left,r.top+y,r.right,r.top+y+1};
            FillRect(dc,&band,brush);
        }
    }
    // Taper the reflection on the polished lip, away from the key light.
    const int span=r.right-r.left-2*radius;
    for(int i=0;i<32;i++) {
        const int d=i-8;
        int light=bg==field?-6:(cloth?26:12)+520/(18+d*d);
        fill(dc,{r.left+radius+span*i/32,r.top+1,r.left+radius+span*(i+1)/32,r.top+2},shade(bg,light));
    }
    line(dc,r.left+radius,r.bottom-2,r.right-radius,r.bottom-2,shade(bg,-10));
    if (saved) RestoreDC(dc,saved);
    if (mask) DeleteObject(mask);
    auto old=SelectObject(dc,GetStockObject(DC_PEN));
    auto brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
    SetDCPenColor(dc,stroke);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius*2,radius*2);
    SelectObject(dc,brush); SelectObject(dc,old);
}
inline void lamp(HDC dc,RECT r,COLORREF color) {
    auto old=SelectObject(dc,GetStockObject(DC_BRUSH));
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,color);
    Ellipse(dc,r.left,r.top,r.right,r.bottom);
    SelectObject(dc,pen); SelectObject(dc,old);
}
inline HFONT make_font(UINT dpi, int size, int weight = FW_NORMAL, const wchar_t* face = L"Segoe UI") {
    return CreateFontW(-px(size, dpi), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}
inline void text(HDC dc, const std::wstring& s, RECT r, HFONT font, COLORREF color,
                 UINT format = DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS) {
    auto old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, s.c_str(), -1, &r, format | DT_NOPREFIX);
    SelectObject(dc, old);
}
inline std::wstring window_text(HWND hwnd) {
    std::wstring s(static_cast<size_t>(GetWindowTextLengthW(hwnd)) + 1, L'\0');
    const int n = GetWindowTextW(hwnd, s.data(), static_cast<int>(s.size()));
    s.resize(static_cast<size_t>(n));
    return s;
}
inline void caption(HWND hwnd) {
    const BOOL dark = TRUE;
    // Windows 10 falls back to its standard caption if the color attributes
    // are unsupported; native close/minimize/maximize remain untouched.
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    const COLORREF bg = blackheart, fg = ivory, edge = bloodglass;
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &bg, sizeof(bg));
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &fg, sizeof(fg));
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &edge, sizeof(edge));
}
inline bool hovered(HWND hwnd) {
    POINT pt{}; GetCursorPos(&pt);
    return WindowFromPoint(pt) == hwnd;
}
inline void focus(HDC dc, RECT r, UINT dpi) {
    InflateRect(&r, -px(3,dpi), -px(3,dpi));
    border(dc, r, flare);
}

enum class ButtonKind { secondary, primary, stop, quiet };
inline void draw_button(const DRAWITEMSTRUCT& item, ButtonKind kind, HFONT font, UINT dpi) {
    const bool disabled = (item.itemState & ODS_DISABLED) != 0;
    const bool pressed = (item.itemState & ODS_SELECTED) != 0;
    const bool hot = !disabled && hovered(item.hwndItem);
    COLORREF bg = RGB(40,40,46), edge = RGB(79,78,82), fg = ivory;
    if (kind == ButtonKind::primary) { bg = hot ? RGB(193, 24, 55) : rebel; edge = RGB(209,56,77); }
    if (kind == ButtonKind::stop) { bg = bloodglass; edge = hot ? rogue : rebel; fg = ivory; }
    if (kind == ButtonKind::quiet) { bg = hot ? bloodglass : panel; edge = hot ? relic : seam; fg = flare; }
    if (kind == ButtonKind::secondary && hot) { bg = RGB(55,52,51); edge = relic; }
    if (pressed) { bg = bloodglass; edge = flare; }
    if (disabled) { bg = panel; edge = seam; fg = dim; }
    fill(item.hDC, item.rcItem, panel);
    clipped_panel(item.hDC, item.rcItem, bg, edge, px(5,dpi));
    RECT label = item.rcItem;
    InflateRect(&label, -px(5,dpi), 0);
    if (pressed) OffsetRect(&label,0,px(1,dpi));
    text(item.hDC, window_text(item.hwndItem), label, font, fg,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (item.itemState & ODS_FOCUS) focus(item.hDC, item.rcItem, dpi);
}

inline LRESULT CALLBACK hover_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_MOUSEMOVE && !GetPropW(hwnd, L"IntenHover")) {
        SetPropW(hwnd, L"IntenHover", reinterpret_cast<HANDLE>(1));
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&track);
        InvalidateRect(hwnd, nullptr, FALSE);
    } else if (msg == WM_MOUSELEAVE) {
        RemovePropW(hwnd, L"IntenHover");
        InvalidateRect(hwnd, nullptr, FALSE);
    } else if (msg == WM_NCDESTROY) {
        RemovePropW(hwnd, L"IntenHover");
        RemoveWindowSubclass(hwnd, hover_proc, id);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}
inline void watch_hover(HWND hwnd) { SetWindowSubclass(hwnd, hover_proc, 1, 0); }

// Keep CB_* messages, native popup, editable child and keyboard behavior. Paint
// only the standard combo's bright Win32 border and dropdown affordance.
inline void draw_combo_chrome(HWND hwnd,HDC dc) {
    RECT r{}; GetClientRect(hwnd,&r);
    COMBOBOXINFO ci{sizeof(ci)};
    if (!GetComboBoxInfo(hwnd,&ci)) return;
    const UINT dpi=GetDpiForWindow(hwnd);
    const bool enabled=IsWindowEnabled(hwnd)!=FALSE;
    const bool focused=GetFocus()==hwnd || GetFocus()==ci.hwndItem;
    const COLORREF edge=enabled&&focused?relic:seam;
    const bool opened=SendMessageW(hwnd,CB_GETDROPPEDSTATE,0,0)!=FALSE;
    RECT arrow=ci.rcButton;
    arrow.left-=1;
    fill(dc,arrow,enabled&&(opened||hovered(hwnd))?bloodglass:field);
    line(dc,arrow.left,arrow.top,arrow.left,arrow.bottom,edge);
    int x=(arrow.left+arrow.right)/2,y=(arrow.top+arrow.bottom)/2;
    const int half=px(4,dpi);
    const POINT pts[]={{x-half,y-2},{x+half,y-2},{x,y+3}};
    polygon(dc,pts,3,enabled?relic:dim,enabled?relic:dim);
    border(dc,r,edge);
    InflateRect(&r,-1,-1); border(dc,r,field);
}
inline LRESULT CALLBACK combo_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
    if (msg==WM_NCDESTROY) RemoveWindowSubclass(hwnd,combo_proc,id);
    const LRESULT result=DefSubclassProc(hwnd,msg,wp,lp);
    if (msg==WM_PAINT) {
        HDC dc=GetDC(hwnd);
        if (dc) {draw_combo_chrome(hwnd,dc); ReleaseDC(hwnd,dc);}
    } else if (msg==WM_PRINTCLIENT && wp) {
        draw_combo_chrome(hwnd,reinterpret_cast<HDC>(wp));
    } else if (msg==WM_SETFOCUS||msg==WM_KILLFOCUS||msg==WM_ENABLE||msg==CB_SHOWDROPDOWN) {
        InvalidateRect(hwnd,nullptr,FALSE);
    }
    return result;
}
inline void style_combo(HWND hwnd) {
    SetWindowTheme(hwnd,L"",L"");
    COMBOBOXINFO info{sizeof(info)};
    if (GetComboBoxInfo(hwnd,&info) && info.hwndItem && info.hwndItem!=hwnd)
        SendMessageW(info.hwndItem,EM_SETMARGINS,EC_LEFTMARGIN,px(6,GetDpiForWindow(hwnd)));
    SetWindowSubclass(hwnd,combo_proc,2,0);
    watch_hover(hwnd);
}

inline bool scrollbar_high_contrast() {
    HIGHCONTRASTW contrast{sizeof(contrast)};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0) &&
           (contrast.dwFlags&HCF_HIGHCONTRASTON);
}
struct BankScrollInteraction {
    int pressed=0, hot=0, grab=0;
};
struct BankRail {
    HWND list{}, rail{};
    RECT area{};
    bool sizing=false;
    int wheel_delta=0;
    BankScrollInteraction input{};
};
inline BankRail bank_rail;
#ifdef FYX_STUDIO_FIXTURE
inline void (*rail_frame_probe)(HDC,RECT)=nullptr;
#endif
inline constexpr COLORREF rail_track=RGB(49,12,22);
inline constexpr COLORREF rail_thumb=RGB(170,24,52);
inline SCROLLBARINFO rail_geometry(HWND rail) {
    SCROLLBARINFO bar{sizeof(bar)};
    GetWindowRect(rail,&bar.rcScrollBar);
    const int height=bar.rcScrollBar.bottom-bar.rcScrollBar.top;
    bar.dxyLineButton=std::min<int>(height/3,bar.rcScrollBar.right-bar.rcScrollBar.left);
    const int track=height-2*bar.dxyLineButton;
    SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_POS|SIF_PAGE};
    GetScrollInfo(rail,SB_CTL,&info);
    const int count=std::max(1,info.nMax+1);
    const int last=std::max(0,count-static_cast<int>(info.nPage));
    const int length=std::min(track,std::max(px(24,GetDpiForWindow(rail)),MulDiv(track,info.nPage,count)));
    bar.xyThumbTop=bar.dxyLineButton+MulDiv(track-length,info.nPos,std::max(1,last));
    bar.xyThumbBottom=bar.xyThumbTop+length;
    if(!info.nPos) bar.rgstate[1]=STATE_SYSTEM_UNAVAILABLE;
    if(info.nPos>=last) bar.rgstate[5]=STATE_SYSTEM_UNAVAILABLE;
    return bar;
}
inline constexpr UINT_PTR bank_scroll_repeat=0x7f54;
inline int scrollbar_part(const SCROLLBARINFO& bar, POINT p) {
    if(!PtInRect(&bar.rcScrollBar,p) ||
       (bar.rgstate[0]&(STATE_SYSTEM_INVISIBLE|STATE_SYSTEM_OFFSCREEN|STATE_SYSTEM_UNAVAILABLE))) return 0;
    const int y=p.y-bar.rcScrollBar.top;
    if(y<bar.dxyLineButton) return 1;
    if(y>=bar.rcScrollBar.bottom-bar.rcScrollBar.top-bar.dxyLineButton) return 5;
    if(y<bar.xyThumbTop) return 2;
    if(y<bar.xyThumbBottom) return 3;
    return 4;
}
inline POINT scrollbar_point(HWND hwnd, LPARAM lp, bool client) {
    POINT p{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};
    if(client) ClientToScreen(hwnd,&p);
    return p;
}
inline int scrollbar_drag_position(const SCROLLBARINFO& bar,const SCROLLINFO& info,int y,int grab) {
    const int travel=bar.rcScrollBar.bottom-bar.rcScrollBar.top-2*bar.dxyLineButton-
                     (bar.xyThumbBottom-bar.xyThumbTop);
    const int last=std::max(info.nMin,info.nMax-static_cast<int>(info.nPage?info.nPage-1:0));
    if(travel<=0 || last==info.nMin) return info.nMin;
    return info.nMin+MulDiv(std::clamp<int>(y-bar.rcScrollBar.top-grab-bar.dxyLineButton,0,travel),
                           last-info.nMin,travel);
}
inline void bank_scroll_step(HWND hwnd,int part) {
    const int command=part==1?SB_LINEUP:part==2?SB_PAGEUP:part==4?SB_PAGEDOWN:SB_LINEDOWN;
    SendMessageW(hwnd,WM_VSCROLL,command,0);
}
inline void paint_scrollbar(HWND hwnd,HDC dc,bool browse) {
    if(!dc || scrollbar_high_contrast()) return;
    const bool bank=hwnd==bank_rail.rail;
    SCROLLBARINFO si=bank?rail_geometry(hwnd):SCROLLBARINFO{sizeof(si)};
    if ((!bank && !GetScrollBarInfo(hwnd,OBJID_VSCROLL,&si)) ||
        (si.rgstate[0] & (STATE_SYSTEM_INVISIBLE|STATE_SYSTEM_OFFSCREEN))) return;
    RECT win{}; GetWindowRect(hwnd,&win);
    RECT r=si.rcScrollBar; OffsetRect(&r,-win.left,-win.top);
    if (r.right<=r.left || r.bottom<=r.top) return;
    const int saved=SaveDC(dc);
    if(!saved) return;
    IntersectClipRect(dc,r.left,r.top,r.right,r.bottom);
    const UINT dpi=GetDpiForWindow(hwnd);
    if (browse) material_fill(dc,r,blackheart,Material::obsidian);
    else fill(dc,r,bank?rail_track:blackheart);
    line(dc,r.left,r.top,r.left,r.bottom,seam);
    const bool enabled=(si.rgstate[0]&STATE_SYSTEM_UNAVAILABLE)==0;
    const int mid=(r.left+r.right)/2, a=px(4,dpi);
    const int top=r.top+si.dxyLineButton/2, bottom=r.bottom-si.dxyLineButton/2;
    const auto& active=bank_rail.input;
    const auto arrow_color=[&](int part){
        if(!enabled || (si.rgstate[part]&STATE_SYSTEM_UNAVAILABLE)) return dim;
        return (bank && (active.pressed==part || active.hot==part)) ||
               (si.rgstate[part]&(STATE_SYSTEM_PRESSED|STATE_SYSTEM_HOTTRACKED))?flare:relic;
    };
    const int half=px(3,dpi), tip=px(2,dpi);
    const POINT up[]={{mid-a,top+tip},{mid+a,top+tip},{mid,top-half}};
    const POINT down[]={{mid-a,bottom-tip},{mid+a,bottom-tip},{mid,bottom+half}};
    polygon(dc,up,3,arrow_color(1),arrow_color(1));
    polygon(dc,down,3,arrow_color(5),arrow_color(5));
    if (enabled && si.xyThumbBottom>si.xyThumbTop) {
        RECT thumb{r.left+px(3,dpi),r.top+si.xyThumbTop,r.right-px(3,dpi),r.top+si.xyThumbBottom};
        // Keep the thumb clipped to the actual native track, even at odd DPI.
        RECT track{r.left,r.top+si.dxyLineButton,r.right,r.bottom-si.dxyLineButton};
        RECT clipped{};
        if(IntersectRect(&clipped,&thumb,&track)) {
            thumb=clipped;
            if (thumb.right-thumb.left >= px(7,dpi) && thumb.bottom-thumb.top >= px(8,dpi)) {
                InflateRect(&thumb,0,-px(1,dpi));
                const bool dragging=(si.rgstate[3]&STATE_SYSTEM_PRESSED)!=0 ||
                    (bank && active.pressed==3);
                const bool hot=(si.rgstate[3]&STATE_SYSTEM_HOTTRACKED)!=0 ||
                    (bank && active.hot==3);
                // Quiet crimson when idle; brighter enamel only during interaction.
                clipped_panel(dc,thumb,bank?(dragging?RGB(237,47,75):hot?RGB(207,34,63):rail_thumb):
                              dragging?rebel:hot?RGB(124,24,43):bloodglass,
                              dragging||hot?flare:relic,px(2,dpi));
                if (thumb.bottom-thumb.top >= px(22,dpi)) {
                    const int center=(thumb.top+thumb.bottom)/2;
                    for(int y : {-3,0,3}) line(dc,thumb.left+px(2,dpi),center+px(y,dpi),
                                              thumb.right-px(2,dpi),center+px(y,dpi),relic);
                }
            } else {
                material_fill(dc,thumb,bloodglass,Material::felt);
                border(dc,thumb,relic);
            }
        }
    }
    RestoreDC(dc,saved);
}

// The bank has no WS_VSCROLL. A separate child keeps listbox pixel scrolling
// and native non-client painting entirely outside the red rail.
inline void sync_bank_rail(bool layout=false) {
    auto& b=bank_rail;
    if(b.sizing || IsRectEmpty(&b.area) || !IsWindow(b.rail) || !IsWindow(b.list)) return;
    b.sizing=true;
    const int height=b.area.bottom-b.area.top;
    const int item=std::max(1,int(SendMessageW(b.list,LB_GETITEMHEIGHT,0,0)));
    const int count=int(SendMessageW(b.list,LB_GETCOUNT,0,0));
    const int page=std::max(1,height/item);
    const bool overflow=count>page;
    const int width=overflow?px(17,GetDpiForWindow(b.list)):0;
    if(layout || overflow!=bool(GetWindowLongPtrW(b.rail,GWL_STYLE)&WS_VISIBLE)) {
        if(!overflow) {
            if(GetCapture()==b.rail) SendMessageW(b.rail,WM_CANCELMODE,0,0);
            ShowWindow(b.rail,SW_HIDE);
        }
        MoveWindow(b.list,b.area.left,b.area.top,b.area.right-b.area.left-width,height,TRUE);
        if(overflow) MoveWindow(b.rail,b.area.right-width,b.area.top,width,height,FALSE);
    }
    if(overflow) {
        const int pos=int(SendMessageW(b.list,LB_GETTOPINDEX,0,0));
        SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS,0,count-1,UINT(page),pos,0};
        SetScrollInfo(b.rail,SB_CTL,&info,FALSE);
        if(!(GetWindowLongPtrW(b.rail,GWL_STYLE)&WS_VISIBLE)) ShowWindow(b.rail,SW_SHOWNOACTIVATE);
        InvalidateRect(b.rail,nullptr,FALSE);
    }
    b.sizing=false;
}

inline LRESULT CALLBACK bank_list_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
    if(msg==WM_MOUSEWHEEL) {
        // LISTBOX ignores wheel events without WS_VSCROLL. Retain fractional
        // high-resolution wheel deltas and respect the user's page setting.
        auto& b=bank_rail;
        if(!(GetWindowLongPtrW(b.rail,GWL_STYLE)&WS_VISIBLE)) { b.wheel_delta=0; return 0; }
        b.wheel_delta+=GET_WHEEL_DELTA_WPARAM(wp);
        const int steps=b.wheel_delta/WHEEL_DELTA;
        b.wheel_delta%=WHEEL_DELTA;
        UINT lines=3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
        SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};
        if(steps && lines && GetScrollInfo(b.rail,SB_CTL,&info)) {
            const int stride=static_cast<int>(std::min(lines,info.nPage));
            const int last=std::max(0,info.nMax+1-static_cast<int>(info.nPage));
            SendMessageW(hwnd,LB_SETTOPINDEX,std::clamp(info.nPos-steps*stride,0,last),0);
        }
        return 0;
    }
    if(msg==WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd,bank_list_proc,id);
        bank_rail.list=nullptr;
    }
    const auto result=DefSubclassProc(hwnd,msg,wp,lp);
    switch(msg) {
        case WM_MOUSEWHEEL: case WM_VSCROLL: case WM_KEYDOWN: case WM_CHAR:
        case LB_SETTOPINDEX: case LB_SETCURSEL: case LB_SETCARETINDEX:
        case LB_INSERTSTRING: case LB_ADDSTRING: case LB_DELETESTRING:
        case LB_RESETCONTENT: case LB_SETITEMHEIGHT: case WM_SETFONT:
            sync_bank_rail(); break;
    }
    return result;
}

inline LRESULT CALLBACK bank_rail_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
    auto& state=bank_rail.input;
    const auto list=bank_rail.list;
    if(msg==WM_NCDESTROY) {
        KillTimer(hwnd,bank_scroll_repeat);
        bank_rail.rail=nullptr;
        RemoveWindowSubclass(hwnd,bank_rail_proc,id);
        return DefSubclassProc(hwnd,msg,wp,lp);
    }
    if(state.pressed && (msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE || msg==WM_LBUTTONUP ||
       msg==WM_SETTINGCHANGE || (msg==WM_KEYDOWN && wp==VK_ESCAPE))) {
        state={};
        KillTimer(hwnd,bank_scroll_repeat);
        if(GetCapture()==hwnd && msg!=WM_CAPTURECHANGED) ReleaseCapture();
        InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    }
    if(msg==WM_MOUSEWHEEL) return SendMessageW(list,msg,wp,lp);
    if(scrollbar_high_contrast()) return DefSubclassProc(hwnd,msg,wp,lp);
    switch(msg) {
        case WM_ERASEBKGND: return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC target=BeginPaint(hwnd,&ps);
            RECT area{}; GetClientRect(hwnd,&area);
            // A complete memory frame also works for clipped/offscreen windows.
            HDC memory=CreateCompatibleDC(target);
            auto bitmap=CreateCompatibleBitmap(target,area.right,area.bottom);
            auto old=memory && bitmap?SelectObject(memory,bitmap):nullptr;
            HDC frame=old?memory:target;
            paint_scrollbar(hwnd,frame,false);
#ifdef FYX_STUDIO_FIXTURE
            if(rail_frame_probe) rail_frame_probe(frame,area);
#endif
            if(old) {
                BitBlt(target,0,0,area.right,area.bottom,memory,0,0,SRCCOPY);
                SelectObject(memory,old);
            }
            if(bitmap) DeleteObject(bitmap);
            if(memory) DeleteDC(memory);
            EndPaint(hwnd,&ps);
            return 0;
        }
        case WM_PRINTCLIENT: case WM_PRINT:
            paint_scrollbar(hwnd,reinterpret_cast<HDC>(wp),false);
            return 0;
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
            const auto bar=rail_geometry(hwnd);
            const POINT p=scrollbar_point(hwnd,lp,true);
            const int part=scrollbar_part(bar,p);
            if(!part || (bar.rgstate[part]&STATE_SYSTEM_UNAVAILABLE)) return 0;
            state={part,part,int(p.y-bar.rcScrollBar.top-bar.xyThumbTop)};
            SetCapture(hwnd);
            if(GetCapture()!=hwnd) { state={}; return 0; }
            if(part!=3) {
                bank_scroll_step(list,part);
                SetTimer(hwnd,bank_scroll_repeat,350,nullptr);
            }
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            const auto bar=rail_geometry(hwnd);
            const POINT p=scrollbar_point(hwnd,lp,true);
            if(state.pressed==3) {
                SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};
                if(GetScrollInfo(hwnd,SB_CTL,&info)) {
                    int index=scrollbar_drag_position(bar,info,p.y,state.grab);
                    if(index!=info.nPos) SendMessageW(list,LB_SETTOPINDEX,index,0);
                }
            }
            TRACKMOUSEEVENT tracking{sizeof(tracking),TME_LEAVE,hwnd,0};
            TrackMouseEvent(&tracking);
            state.hot=scrollbar_part(bar,p);
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        case WM_MOUSELEAVE:
            state.hot=0;
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        case WM_TIMER:
            if(wp==bank_scroll_repeat) {
                if(state.pressed && state.pressed!=3 && GetCapture()==hwnd) {
                    SetTimer(hwnd,bank_scroll_repeat,55,nullptr);
                    POINT p{}; GetCursorPos(&p);
                    const auto bar=rail_geometry(hwnd);
                    if(scrollbar_part(bar,p)==state.pressed && !(bar.rgstate[state.pressed]&STATE_SYSTEM_UNAVAILABLE))
                        bank_scroll_step(list,state.pressed);
                } else KillTimer(hwnd,bank_scroll_repeat);
                return 0;
            }
            break;
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}
inline void create_bank_rail(HWND list) {
    bank_rail={};
    bank_rail.list=list;
    bank_rail.rail=CreateWindowExW(0,L"SCROLLBAR",L"Camera bank scroll",WS_CHILD|SBS_VERT,
        0,0,1,1,GetParent(list),nullptr,GetModuleHandleW(nullptr),nullptr);
    SetWindowSubclass(bank_rail.rail,bank_rail_proc,6,0);
    SetWindowSubclass(list,bank_list_proc,7,0);
}

inline void draw_scrollbar(HWND hwnd,bool browse) {
    if(!IsWindowVisible(hwnd) || scrollbar_high_contrast()) return;
    if(HDC dc=GetWindowDC(hwnd)) {
        paint_scrollbar(hwnd,dc,browse);
        ReleaseDC(hwnd,dc);
    }
}
// Two one-shot repairs cover deferred non-client redraws; never poll idle bars.
inline constexpr UINT_PTR scrollbar_repair_soon=0x7f52, scrollbar_repair_late=0x7f53;
inline void repair_scrollbar_later(HWND hwnd) {
    if(!IsWindowVisible(hwnd) || scrollbar_high_contrast()) return;
    SetTimer(hwnd,scrollbar_repair_soon,40,nullptr);
    SetTimer(hwnd,scrollbar_repair_late,200,nullptr);
}
inline LRESULT CALLBACK scrollbar_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR browse) {
    if(msg==WM_NCDESTROY) {
        KillTimer(hwnd,scrollbar_repair_soon);
        KillTimer(hwnd,scrollbar_repair_late);
        RemoveWindowSubclass(hwnd,scrollbar_proc,id);
        return DefSubclassProc(hwnd,msg,wp,lp);
    }
    if(msg==WM_TIMER && (wp==scrollbar_repair_soon || wp==scrollbar_repair_late)) {
        KillTimer(hwnd,wp);
        draw_scrollbar(hwnd,browse!=0);
        return 0;
    }
    const LRESULT result=DefSubclassProc(hwnd,msg,wp,lp);
    if(!IsWindow(hwnd)) return result;
    switch(msg) {
        case WM_PRINT:
            if(wp && (lp&PRF_NONCLIENT)) paint_scrollbar(hwnd,reinterpret_cast<HDC>(wp),browse!=0);
            break;
        case WM_NCMOUSEMOVE:
            if(wp==HTVSCROLL) {
                TRACKMOUSEEVENT tracking{sizeof(tracking),TME_LEAVE|TME_NONCLIENT,hwnd,0};
                TrackMouseEvent(&tracking);
                draw_scrollbar(hwnd,browse!=0);
            }
            break;
        case WM_NCMOUSELEAVE: case WM_MOUSELEAVE:
        case WM_NCLBUTTONDOWN: case WM_NCLBUTTONUP: case WM_LBUTTONUP:
        case WM_CANCELMODE: case WM_CAPTURECHANGED:
        case WM_NCACTIVATE: case WM_SETFOCUS: case WM_KILLFOCUS:
        case WM_SHOWWINDOW: case WM_ENABLE: case WM_WINDOWPOSCHANGED:
        case WM_THEMECHANGED: case WM_SYSCOLORCHANGE: case WM_SETTINGCHANGE:
            draw_scrollbar(hwnd,browse!=0);
            repair_scrollbar_later(hwnd);
            break;
        case WM_VSCROLL:
            draw_scrollbar(hwnd,browse!=0);
            if(LOWORD(wp)==SB_ENDSCROLL) repair_scrollbar_later(hwnd);
            break;
        case WM_NCPAINT: case WM_PAINT: case WM_MOUSEWHEEL:
        case WM_SIZE: case WM_KEYDOWN: case WM_KEYUP:
        case LB_SETTOPINDEX: case LB_SETCURSEL: case LB_ADDSTRING:
        case LB_INSERTSTRING: case LB_DELETESTRING: case LB_RESETCONTENT: case LB_SETITEMHEIGHT:
            draw_scrollbar(hwnd,browse!=0);
            break;
    }
    return result;
}
inline void style_scrollbar(HWND hwnd,bool browse=false) {
    SetWindowSubclass(hwnd,scrollbar_proc,3,browse);
    draw_scrollbar(hwnd,browse);
    repair_scrollbar_later(hwnd);
}

// The standard checkbox keeps its BM_GETCHECK/BM_SETCHECK, keyboard and
// accessibility behavior; only its painting is replaced.
inline LRESULT CALLBACK checkbox_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(hwnd, &ps);
        RECT rc{}; GetClientRect(hwnd, &rc); fill(dc, rc, panel);
        const UINT dpi = GetDpiForWindow(hwnd);
        const int side = px(17,dpi), top = (rc.bottom-side)/2;
        RECT box{0,top,side,top+side};
        const bool checked = SendMessageW(hwnd, BM_GETCHECK, 0, 0) == BST_CHECKED;
        const bool enabled=IsWindowEnabled(hwnd)!=FALSE;
        clipped_panel(dc,box,enabled && checked?rebel:field,
            !enabled?dim:hovered(hwnd)?flare:checked?rogue:relic,px(3,dpi));
        if (checked) {
            line(dc,px(4,dpi),top+px(8,dpi),px(7,dpi),top+px(12,dpi),ivory,px(2,dpi));
            line(dc,px(7,dpi),top+px(12,dpi),px(14,dpi),top+px(4,dpi),ivory,px(2,dpi));
        }
        RECT label = rc; label.left = side + px(8,dpi);
        text(dc,window_text(hwnd),label,reinterpret_cast<HFONT>(SendMessageW(hwnd,WM_GETFONT,0,0)),
             IsWindowEnabled(hwnd) ? ivory : dim);
        if (GetFocus()==hwnd) line(dc,0,rc.bottom-1,rc.right,rc.bottom-1,flare);
        EndPaint(hwnd,&ps); return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hwnd, checkbox_proc, id);
    const LRESULT result = DefSubclassProc(hwnd,msg,wp,lp);
    if (msg == BM_SETCHECK || msg == WM_LBUTTONUP || msg == WM_KEYUP || msg == WM_SETFOCUS ||
        msg == WM_KILLFOCUS || msg == WM_ENABLE || msg == WM_SETTEXT) InvalidateRect(hwnd,nullptr,FALSE);
    return result;
}

inline LRESULT CALLBACK edit_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
    if (msg==WM_NCDESTROY) RemoveWindowSubclass(hwnd,edit_proc,id);
    if (msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==WM_ENABLE) {
        RECT r{}; GetWindowRect(hwnd,&r);
        MapWindowPoints(nullptr,GetParent(hwnd),reinterpret_cast<POINT*>(&r),2);
        const int pad=px(10,GetDpiForWindow(hwnd));
        InflateRect(&r,pad,pad);
        InvalidateRect(GetParent(hwnd),&r,FALSE);
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

inline LRESULT control_color(UINT msg, HDC dc, HWND child) {
    if (msg == WM_CTLCOLORSTATIC) {
        SetTextColor(dc, IsWindowEnabled(child) ? ash : dim);
        SetBkMode(dc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(panel_brush());
    }
    SetTextColor(dc, IsWindowEnabled(child) ? ivory : dim);
    SetBkColor(dc,field);
    return reinterpret_cast<LRESULT>(field_brush());
}
} // namespace fyxcam::controller::inten
