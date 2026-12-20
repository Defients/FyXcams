// The dialog manager owns the modal loop, tab order, default action and focus
// restoration. Native push buttons keep their roles and keyboard behaviour.
struct StudioDialog {
    struct Action { int id; std::wstring label; HWND control=nullptr; };
    std::wstring title, body;
    std::vector<Action> actions;
    UINT severity;
    HFONT font=nullptr, heading=nullptr;
    HWND message=nullptr;
    UINT dpi=96;
    static constexpr DWORD style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|WS_CLIPCHILDREN;

    ~StudioDialog() {
        if (font) DeleteObject(font);
        if (heading) DeleteObject(heading);
    }

    static LRESULT CALLBACK button_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
        if (msg==WM_NCDESTROY) RemoveWindowSubclass(hwnd,button_proc,id);
        if (msg==WM_ERASEBKGND) return TRUE;
        if (msg==WM_PAINT) {
            auto& dlg=*reinterpret_cast<StudioDialog*>(data);
            PAINTSTRUCT ps{};
            DRAWITEMSTRUCT item{};
            item.hwndItem=hwnd;
            item.hDC=BeginPaint(hwnd,&ps);
            GetClientRect(hwnd,&item.rcItem);
            if (GetFocus()==hwnd) item.itemState|=ODS_FOCUS;
            if (SendMessageW(hwnd,BM_GETSTATE,0,0)&BST_PUSHED) item.itemState|=ODS_SELECTED;
            auto kind=hwnd==dlg.actions.front().control?inten::ButtonKind::primary:inten::ButtonKind::secondary;
            inten::draw_button(item,kind,dlg.font,dlg.dpi);
            EndPaint(hwnd,&ps);
            return 0;
        }
        const auto result=DefSubclassProc(hwnd,msg,wp,lp);
        if (msg==WM_KILLFOCUS || msg==WM_SETFOCUS || msg==BM_SETSTATE || msg==BM_SETSTYLE)
            InvalidateRect(hwnd,nullptr,FALSE);
        return result;
    }

    void layout(HWND hwnd,const RECT* suggested=nullptr) {
        dpi=GetDpiForWindow(hwnd);
        auto px=[&](int n){return inten::px(n,dpi);};
        HFONT old=font;
        font=inten::make_font(dpi,15);
        if (heading) DeleteObject(heading);
        heading=inten::make_font(dpi,20,FW_SEMIBOLD);
        const int width=px(actions.size()>2?526:462);
        RECT area{0,0,width-px(44),0};
        HDC dc=GetDC(hwnd);
        auto prior=SelectObject(dc,font);
        DrawTextW(dc,body.c_str(),-1,&area,DT_NOPREFIX|DT_CALCRECT|DT_WORDBREAK|DT_EDITCONTROL);
        SelectObject(dc,prior);
        ReleaseDC(hwnd,dc);
        HWND owner=GetWindow(hwnd,GW_OWNER);
        RECT anchor{};
        if (suggested) anchor=*suggested;
        else GetWindowRect(owner,&anchor);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&mi);
        const RECT work=mi.rcWork;
        if (!suggested && (IsIconic(owner)||!IsWindowVisible(owner))) anchor=work;
        const int limit=std::max<int>(px(60),work.bottom-work.top-px(230));
        const bool scroll=area.bottom>limit || area.right>width-px(44);
        const int lines=scroll ? std::min(limit,std::max(px(120),int(area.bottom)+px(48))) : area.bottom+px(4);
        const int height=px(148)+lines;
        RECT bounds{0,0,width,height};
        AdjustWindowRectExForDpi(&bounds,style,FALSE,WS_EX_DLGMODALFRAME,dpi);
        const LONG w=bounds.right-bounds.left,h=bounds.bottom-bounds.top;
        SetWindowPos(hwnd,nullptr,
            std::clamp((anchor.left+anchor.right-w)/2,work.left,std::max(work.left,work.right-w)),
            std::clamp((anchor.top+anchor.bottom-h)/2,work.top,std::max(work.top,work.bottom-h)),
            w,h,SWP_NOZORDER|SWP_NOACTIVATE);
        if (!message) {
            message=CreateWindowExW(0,L"EDIT",body.c_str(),WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_READONLY|
                WS_VSCROLL|WS_TABSTOP,0,0,1,1,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
            inten::style_scrollbar(message);
        }
        SendMessageW(message,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        MoveWindow(message,px(22),px(76),width-px(44),lines,TRUE);
        ShowScrollBar(message,SB_VERT,scroll);
        int right=width-px(22);
        for(auto it=actions.rbegin();it!=actions.rend();++it) {
            const int bw=px(it->label.size()<8?100:actions.size()==3?168:182);
            right-=bw;
            SendMessageW(it->control,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
            MoveWindow(it->control,right,height-px(55),bw,px(36),TRUE);
            right-=px(10);
        }
        if (old) DeleteObject(old);
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }

    static INT_PTR CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        auto self=reinterpret_cast<StudioDialog*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if (msg==WM_INITDIALOG) {
            self=reinterpret_cast<StudioDialog*>(lp);
            SetWindowLongPtrW(hwnd,DWLP_USER,lp);
            SetWindowTextW(hwnd,self->title.c_str());
            inten::caption(hwnd);
            for(auto& a:self->actions) {
                a.control=CreateWindowExW(0,L"BUTTON",a.label.c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|
                    (&a==&self->actions.back()?BS_DEFPUSHBUTTON:BS_PUSHBUTTON),0,0,1,1,hwnd,
                    reinterpret_cast<HMENU>(INT_PTR(a.id)),GetModuleHandleW(nullptr),nullptr);
                inten::watch_hover(a.control);
                SetWindowSubclass(a.control,button_proc,2,lp);
            }
            self->layout(hwnd);
            SendMessageW(hwnd,DM_SETDEFID,self->actions.back().id,0);
            SetFocus(self->actions.back().control);
            return FALSE;
        }
        if (!self) return FALSE;
        switch(msg) {
        case WM_DPICHANGED: self->layout(hwnd,reinterpret_cast<RECT*>(lp)); return TRUE;
        case WM_COMMAND:
            if (LOWORD(wp)==IDCANCEL) {EndDialog(hwnd,IDCANCEL); return TRUE;}
            for (auto& a:self->actions) if (LOWORD(wp)==a.id) {EndDialog(hwnd,a.id);return TRUE;}
            break;
        case WM_CTLCOLORSTATIC:
            SetTextColor(reinterpret_cast<HDC>(wp),inten::ivory);
            SetBkColor(reinterpret_cast<HDC>(wp),inten::panel);
            return reinterpret_cast<INT_PTR>(inten::panel_brush());
        case WM_ERASEBKGND: return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            auto dc=BeginPaint(hwnd,&ps);
            const auto dpi=self->dpi;
            RECT r{}; GetClientRect(hwnd,&r);
            inten::fill(dc,r,inten::panel);
            r.bottom=inten::px(56,dpi);
            inten::material_banner(dc,r);
            const int side=inten::px(34,dpi);
            auto icon=static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),
                IMAGE_ICON,side,side,LR_SHARED));
            if(icon) DrawIconEx(dc,inten::px(16,dpi),inten::px(11,dpi),icon,side,side,0,nullptr,DI_NORMAL);
            r.left=inten::px(62,dpi);
            r.right-=inten::px(14,dpi);
            auto title=self->title;
            if (title==L"FyXcams") title=self->severity==MB_ICONERROR?L"Camera error":
                self->severity==MB_ICONWARNING?L"Check camera settings":L"FyXcams";
            inten::text(dc,title,r,self->heading,inten::ivory);
            EndPaint(hwnd,&ps);
            return TRUE;
        }
        }
        return FALSE;
    }

    int show(HWND owner) {
        for(size_t i=0;(i=body.find(L'\n',i))!=std::wstring::npos;++i)
            if (i==0 || body[i-1]!=L'\r') body.insert(i++,1,L'\r');
        struct alignas(DWORD) Template { DLGTEMPLATE header; WORD menu,cls,title; } resource{};
        resource.header.style=style;
        const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&resource.header,
            owner,proc,reinterpret_cast<LPARAM>(this));
        if (result==-1) {
            // Fail closed for choices if the dialog manager cannot allocate a template.
            MessageBoxW(owner,body.c_str(),title.c_str(),MB_OK|severity);
            return IDCANCEL;
        }
        return static_cast<int>(result);
    }
};

int notice(HWND owner,const wchar_t* body,const wchar_t* title,UINT flags) {
    StudioDialog dlg{title,body,{{IDOK,L"OK"}},flags & MB_ICONMASK};
    return dlg.show(owner);
}
int notice(HWND owner,const char* body,const char* title,UINT flags) {
    auto wide=[](const char* s){
        std::wstring result(MultiByteToWideChar(CP_ACP,0,s,-1,nullptr,0),L'\0');
        MultiByteToWideChar(CP_ACP,0,s,-1,result.data(),int(result.size()));
        return result;
    };
    return notice(owner,wide(body).c_str(),wide(title).c_str(),flags);
}
