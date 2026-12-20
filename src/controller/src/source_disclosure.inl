std::optional<std::wstring> observed_caption() {
    const auto lease=g_state.draft_binding;
    if(!lease || !fyxcam::verify_window(lease->proof)) return {};
    HWND target=reinterpret_cast<HWND>(lease->proof.hwnd);
    auto caption=get_window_text_string(target);
    if(!IsWindowVisible(target) || !fyxcam::verify_window(lease->proof)) return {};
    return caption;
}

std::wstring follow_label(const std::wstring& selected,const std::optional<std::wstring>& current) {
    if(!current) return L"Window unavailable \u00b7 Browse again";
    if(!current->empty() && selected==*current) return L"Following window";
    return L"Following \u00b7 "+(current->empty()?std::wstring(L"Untitled window"):*current);
}

// Render the inactive edit ourselves, with a stable clipping rectangle.
// Leave the actual edit buffer, native selection and caret untouched.
int marquee_offset(ULONGLONG elapsed, int limit, UINT dpi) {
    if(elapsed<=600 || limit<=0) return 0;
    // Accumulate subpixel motion from elapsed time rather than timer ticks.
    return static_cast<int>((std::min)(static_cast<ULONGLONG>(limit),
                                       (elapsed-600)*44*dpi/96000));
}

RECT marquee_area(HWND control,bool label) {
    RECT r{};
    GetClientRect(control,&r);
    if(!label) {
        RECT formatting{};
        SendMessageW(control,EM_GETRECT,0,reinterpret_cast<LPARAM>(&formatting));
        if(formatting.right>formatting.left && formatting.bottom>formatting.top) {
            RECT clipped{};
            if(IntersectRect(&clipped,&r,&formatting)) {
                r.left=clipped.left;
                r.right=clipped.right;
            }
        }
        r.left+=inten::px(3,g_state.dpi);
        r.right-=inten::px(3,g_state.dpi);
    }
    return r;
}

LRESULT CALLBACK source_edit_proc(HWND control,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR) {
    constexpr UINT_PTR timer=777;
    struct State {
        ULONGLONG began{};
        int offset{},limit{};
    };
    static State states[2];
    const bool label=id==772;
    auto& state=states[label];
    auto reset=[&] {
        KillTimer(control,timer);
        state={};
        InvalidateRect(control,nullptr,FALSE);
    };
    const bool window_source=g_state.source_type &&
        SendMessageW(g_state.source_type,CB_GETCURSEL,0,0)==1;
    const bool inactive=GetFocus()!=control;
    const bool eligible=window_source && inactive && IsWindowEnabled(control);
    auto font=[&] {
        auto f=reinterpret_cast<HFONT>(SendMessageW(control,WM_GETFONT,0,0));
        return f ? f : (label?g_state.label_font:g_state.font);
    };
    auto motion_allowed=[] {
        HIGHCONTRASTW hc{sizeof(hc)};
        SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
        return !(hc.dwFlags&HCF_HIGHCONTRASTON) && inten::motion_enabled();
    };
    if(msg==WM_MOUSEMOVE && eligible && !state.began) {
        TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,control,0};
        TrackMouseEvent(&track);
        const auto value=get_window_text_string(control);
        const auto area=marquee_area(control,label);
        auto dc=GetDC(control);
        auto old=SelectObject(dc,font());
        SIZE size{};
        GetTextExtentPoint32W(dc,value.data(),static_cast<int>(value.size()),&size);
        SelectObject(dc,old);
        ReleaseDC(control,dc);
        state.limit=(std::max)(0L,size.cx-(area.right-area.left));
        state.began=GetTickCount64();
        if(state.limit && motion_allowed()) SetTimer(control,timer,16,nullptr);
        InvalidateRect(control,nullptr,FALSE);
    }
    if(msg==WM_TIMER && wp==timer) {
        if(!state.began || !eligible || !IsWindowVisible(control) || IsIconic(g_state.hwnd) ||
           GetForegroundWindow()!=g_state.hwnd || !motion_allowed()) {reset();return 0;}
        const int offset=marquee_offset(GetTickCount64()-state.began,state.limit,g_state.dpi);
        if(offset!=state.offset) {
            state.offset=offset;
            InvalidateRect(control,nullptr,FALSE);
        }
        if(offset>=state.limit) KillTimer(control,timer);
        return 0;
    }
    // Even before hover, the inactive source edit shows the original title from
    // its beginning. This also avoids retaining the native horizontal scroll.
    const bool custom=eligible && (!label || state.offset>0);
    if(msg==WM_ERASEBKGND && custom) return 1;
    if(msg==WM_PAINT && custom) {
        PAINTSTRUCT ps{};
        HDC target=BeginPaint(control,&ps);
        RECT client{};
        GetClientRect(control,&client);
        inten::Buffer buffer(target,client);
        HDC dc=buffer.dc;
        FillRect(dc,&client,label?inten::panel_brush():inten::field_brush());
        const auto clip=marquee_area(control,label);
        if(clip.right>clip.left) {
            const int saved=SaveDC(dc);
            IntersectClipRect(dc,clip.left,clip.top,clip.right,clip.bottom);
            auto old=SelectObject(dc,font());
            auto value=get_window_text_string(control);
            SIZE size{};
            GetTextExtentPoint32W(dc,value.data(),static_cast<int>(value.size()),&size);
            TEXTMETRICW tm{};
            GetTextMetricsW(dc,&tm);
            SetTextColor(dc,label?(g_state.follow?inten::flare:inten::ash):inten::ivory);
            SetBkMode(dc,TRANSPARENT);
            // ExtTextOut uses a fixed clip, so the trailing portion cannot draw
            // into the dropdown button or leave native selection artifacts.
            ExtTextOutW(dc,clip.left-state.offset,clip.top+(clip.bottom-clip.top-tm.tmHeight)/2,
                        ETO_CLIPPED,&clip,value.data(),static_cast<UINT>(value.size()),nullptr);
            SelectObject(dc,old);
            RestoreDC(dc,saved);
        }
        buffer.finish();
        EndPaint(control,&ps);
        return 0;
    }
    if(msg==WM_CANCELMODE || msg==WM_SHOWWINDOW || msg==WM_SIZE || msg==WM_SETFONT ||
       msg==WM_MOUSELEAVE || msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==WM_KEYDOWN ||
       msg==WM_LBUTTONDOWN || msg==WM_SETTEXT || msg==WM_ENABLE) reset();
    if(msg==WM_NCDESTROY) {
        KillTimer(control,timer);
        state={};
        RemoveWindowSubclass(control,source_edit_proc,id);
    }
    return DefSubclassProc(control,msg,wp,lp);
}
