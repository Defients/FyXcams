// The layout is in logical pixels; native controls keep their Windows input semantics.
HWND create_control(const wchar_t* cls, const wchar_t* text, DWORD style, int id, HWND parent) {
    const bool is_static = wcscmp(cls,L"STATIC") == 0;
    DWORD full_style = WS_CHILD | WS_VISIBLE | style | (is_static ? 0 : WS_TABSTOP);
    HWND control = CreateWindowExW(0,cls,text,full_style,0,0,1,1,parent,
        reinterpret_cast<HMENU>(static_cast<intptr_t>(id)),nullptr,nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(is_static ? g_state.label_font : g_state.font), TRUE);
    if (wcscmp(cls,L"BUTTON") == 0 && (style & BS_TYPEMASK) == BS_OWNERDRAW) inten::watch_hover(control);
    if (wcscmp(cls,L"COMBOBOX") == 0) inten::style_combo(control);
    if (wcscmp(cls,L"EDIT") == 0) SendMessageW(control,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(0,0));
    if (wcscmp(cls,L"EDIT")==0) SetWindowSubclass(control,inten::edit_proc,5,0);
    return control;
}

void release_fonts() {
    for (HFONT* font : {&g_state.font,&g_state.range_font,&g_state.label_font,&g_state.heading_font,&g_state.icon_font,&g_state.mono_font}) {
        if (*font) DeleteObject(*font);
        *font = nullptr;
    }
    if (g_state.logo) DestroyIcon(g_state.logo);
    g_state.logo = nullptr;
}

void size_camera_help_tip() {
    HWND tip = g_state.camera_help_tip;
    if (!tip) return;
    const UINT dpi = g_state.dpi;
    RECT padding{inten::px(12, dpi), inten::px(8, dpi), inten::px(12, dpi), inten::px(8, dpi)};
    SendMessageW(tip, TTM_SETMARGIN, 0, reinterpret_cast<LPARAM>(&padding));
    SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, inten::px(292, dpi));
    SendMessageW(tip, WM_SETFONT, reinterpret_cast<WPARAM>(g_state.font), TRUE);
}

void add_camera_help_tip(HWND parent, HWND button) {
    HWND tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
                               WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, CW_USEDEFAULT, CW_USEDEFAULT,
                               CW_USEDEFAULT, CW_USEDEFAULT, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!tip) return;
    g_state.camera_help_tip = tip;
    HIGHCONTRASTW contrast{sizeof(contrast)};
    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) ||
        !(contrast.dwFlags & HCF_HIGHCONTRASTON)) {
        SetWindowTheme(tip, L"", L"");
        SendMessageW(tip, TTM_SETTIPBKCOLOR, inten::bloodglass, 0);
        SendMessageW(tip, TTM_SETTIPTEXTCOLOR, inten::ivory, 0);
    }
    SendMessageW(tip, TTM_SETTITLEW, TTI_NONE, reinterpret_cast<LPARAM>(kCameraHelpTitle));
    SendMessageW(tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 20000);
    size_camera_help_tip();
    TOOLINFOW tool{sizeof(tool)};
    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    tool.hwnd = parent;
    tool.uId = reinterpret_cast<UINT_PTR>(button);
    tool.lpszText = const_cast<wchar_t*>(kCameraHelpText);
    SendMessageW(tip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
}

// A tiny enamel-and-brass information badge. Render the geometric icon at
// device resolution with subpixel coverage so it stays crisp at mixed DPI.
std::vector<std::uint32_t> camera_help_pixels(int width,int height,bool hot,bool pressed,
                                            bool disabled,bool focused,bool high_contrast) {
    std::vector<std::uint32_t> pixels(static_cast<size_t>(width)*height);
    const double unit=32.0/(std::min)(width,height);
    auto mix=[](COLORREF a,COLORREF b,double t) {
        t=std::clamp(t,0.0,1.0);
        auto c=[&](int x,int y){return static_cast<int>(std::lround(x+(y-x)*t));};
        return RGB(c(GetRValue(a),GetRValue(b)),c(GetGValue(a),GetGValue(b)),c(GetBValue(a),GetBValue(b)));
    };
    const COLORREF backdrop=high_contrast?GetSysColor(COLOR_BTNFACE):inten::panel;
    const COLORREF glyph=high_contrast?GetSysColor(disabled?COLOR_GRAYTEXT:COLOR_BTNTEXT):
                                      (disabled?inten::dim:hot?inten::ivory:inten::flare);
    const double radius=pressed?11.8:12.6;
    auto sample=[&](double x,double y) {
        const double r=std::hypot(x,y);
        const double light=std::clamp(0.55-y/25.0,0.0,1.0);
        COLORREF result=backdrop;
        if(!high_contrast && hot && !disabled && r<15.0)
            result=mix(backdrop,RGB(103,28,43),0.56*(15.0-r)/2.4);
        if(r<radius) {
            if(high_contrast) result=GetSysColor(COLOR_WINDOW);
            else {
                const auto bottom=hot?RGB(50,12,24):RGB(25,14,22);
                const auto top=hot?RGB(128,25,49):RGB(69,23,36);
                result=mix(bottom,top,light);
            }
            // Brushed champagne rim with a dark outside keyline and inner lip.
            if(r>radius-1.45) result=high_contrast?glyph:
                mix(hot?RGB(147,84,63):RGB(112,73,57),hot?inten::flare:inten::relic,light);
            else if(r>radius-2.15) result=mix(result,high_contrast?glyph:RGB(227,164,102),0.29);
            if(!high_contrast && r>radius-0.38) result=mix(result,backdrop,0.45);
            // The dot and capsule stem form an optically centered, legible i.
            const double stem=std::hypot(x,y-std::clamp(y,-0.9,5.8));
            if(std::hypot(x,y+5.1)<1.65 || stem<1.35) result=glyph;
        }
        if(focused && r>14.0 && r<15.0) result=high_contrast?glyph:inten::flare;
        if(disabled && !high_contrast) result=mix(backdrop,result,0.48);
        return result;
    };
    for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
        unsigned r=0,g=0,b=0;
        for(int sy=0;sy<4;++sy) for(int sx=0;sx<4;++sx) {
            const auto c=sample((x+(sx+0.5)/4.0-width/2.0)*unit,
                                (y+(sy+0.5)/4.0-height/2.0)*unit);
            r+=GetRValue(c);g+=GetGValue(c);b+=GetBValue(c);
        }
        pixels[static_cast<size_t>(y)*width+x]=((r+8)/16<<16)|((g+8)/16<<8)|((b+8)/16);
    }
    return pixels;
}

void draw_camera_help(const DRAWITEMSTRUCT& item) {
    const RECT r=item.rcItem;
    const int width=r.right-r.left,height=r.bottom-r.top;
    if(width<=0 || height<=0) return;
    const bool disabled=(item.itemState&ODS_DISABLED)!=0;
    const bool pressed=!disabled && (item.itemState&ODS_SELECTED)!=0;
    const bool focused=(item.itemState&ODS_FOCUS)!=0;
    const bool hot=!disabled && (inten::hovered(item.hwndItem) ||
                                 (item.itemState&ODS_HOTLIGHT)!=0 || focused);
    HIGHCONTRASTW hc{sizeof(hc)};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
    auto pixels=camera_help_pixels(width,height,hot,pressed,disabled,focused,(hc.dwFlags&HCF_HIGHCONTRASTON)!=0);
    auto info=inten::material_info(width,height);
    SetDIBitsToDevice(item.hDC,r.left,r.top,width,height,0,0,0,height,pixels.data(),&info,DIB_RGB_COLORS);
}

void create_fonts(HWND hwnd) {
    const UINT dpi = g_state.dpi;
    g_state.font = inten::make_font(dpi,16,FW_MEDIUM);
    g_state.range_font = inten::make_font(dpi,14,FW_NORMAL);
    g_state.label_font = inten::make_font(dpi,14,FW_SEMIBOLD);
    g_state.heading_font = inten::make_font(dpi,20,FW_SEMIBOLD);
    g_state.icon_font = inten::make_font(dpi,17,FW_NORMAL,L"Segoe MDL2 Assets");
    g_state.mono_font = inten::make_font(dpi,14,FW_MEDIUM,L"Consolas");
    g_state.logo = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,
        inten::px(72,dpi),inten::px(72,dpi),LR_DEFAULTCOLOR));
    EnumChildWindows(hwnd,[](HWND child,LPARAM)->BOOL {
        wchar_t cls[20]{}; GetClassNameW(child,cls,20);
        HFONT font = wcscmp(cls,L"STATIC") == 0 ? g_state.label_font : g_state.font;
        if (GetDlgCtrlID(child) == IDC_STATUS) font = g_state.mono_font;
        SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        return TRUE;
    },0);
    size_camera_help_tip();
}

void build_controls(HWND hwnd) {
    create_fonts(hwnd);
    auto control = [&](const wchar_t* cls,const wchar_t* label,DWORD style,int id) {
        return create_control(cls,label,style,id,hwnd);
    };
    auto label = [&](const wchar_t* text,int id) { return control(L"STATIC",text,SS_LEFT|SS_NOPREFIX,id); };
    auto button = [&](const wchar_t* text,int id) { return control(L"BUTTON",text,BS_OWNERDRAW,id); };
    g_state.instance_list = control(L"LISTBOX",L"",LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT,IDC_INSTANCE_LIST);
    inten::create_bank_rail(g_state.instance_list);
    SetWindowSubclass(g_state.instance_list,bank_drag_proc,4,0);
    button(L"+  New cam",IDC_NEW_INSTANCE);
    button(L"Actions",IDC_NEW_INSTANCE_MENU);
    control(L"STATIC",L"Select New cam to create your first camera.",SS_CENTER|SS_NOPREFIX,IDC_EMPTY_LIST);
    label(L"Source type",IDC_SOURCE_LABEL);
    add_camera_help_tip(hwnd, button(L"Camera discovery help (F1)",IDC_CAMERA_HELP));
    g_state.source_type = control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL,IDC_SOURCE_TYPE);
    for (const wchar_t* type : {L"Monitor (screen)",L"Window",L"Webcam"}) {
        SendMessageW(g_state.source_type,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(type));
    }
    g_state.source_param_label = control(L"STATIC",L"Display",SS_LEFT|SS_NOPREFIX|SS_NOTIFY|SS_ENDELLIPSIS,IDC_SOURCE_PARAM_LABEL);
    SetWindowSubclass(g_state.source_param_label,source_edit_proc,772,0);
    g_state.source_param = control(L"COMBOBOX",L"",CBS_DROPDOWN|CBS_AUTOHSCROLL|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL,IDC_SOURCE_PARAM);
    COMBOBOXINFO source_info{sizeof(source_info)};
    if(GetComboBoxInfo(g_state.source_param,&source_info) && source_info.hwndItem)
        SetWindowSubclass(source_info.hwndItem,source_edit_proc,771,0);
    button(L"Browse",IDC_BROWSE_SOURCE);
    control(L"STATIC",L"Width 320–7680",SS_OWNERDRAW,IDC_WIDTH_LABEL);
    g_state.width_edit = control(L"EDIT",L"1280",ES_AUTOHSCROLL,IDC_WIDTH);
    control(L"STATIC",L"Height 240–4320",SS_OWNERDRAW,IDC_HEIGHT_LABEL);
    g_state.height_edit = control(L"EDIT",L"720",ES_AUTOHSCROLL,IDC_HEIGHT);
    control(L"STATIC",L"FPS 1–120",SS_OWNERDRAW,IDC_FPS_LABEL);
    g_state.fps_edit = control(L"EDIT",L"30",ES_AUTOHSCROLL,IDC_FPS);
    label(L"Virtual camera name",IDC_NAME_LABEL);
    g_state.device_name_edit = control(L"EDIT",L"",ES_AUTOHSCROLL,IDC_DEVICE_NAME);
    g_state.adaptive_check = control(L"BUTTON",L"Adaptive quality",BS_AUTOCHECKBOX,IDC_ADAPTIVE_QUALITY);
    button(L"Use source size",IDC_USE_SIZE);
    inten::watch_hover(g_state.adaptive_check);
    SetWindowSubclass(g_state.adaptive_check,inten::checkbox_proc,1,0);
    g_state.save_button = button(L"Save",IDC_SAVE);
    g_state.start_stop_button = button(L"Start camera",IDC_START_STOP);
    g_state.status_text = label(L"",IDC_STATUS);
    SendMessageW(g_state.status_text,WM_SETFONT,reinterpret_cast<WPARAM>(g_state.mono_font),TRUE);
    g_state.preview_toggle = button(L"Start preview",IDC_PREVIEW_TOGGLE);
    button(L"Output details",IDC_OUTPUT_DETAILS);
    control(L"STATIC",L"",SS_LEFT|SS_NOPREFIX|SS_ENDELLIPSIS,IDC_GUIDANCE);
    g_state.preview_surface = control(L"STATIC",L"",SS_OWNERDRAW|SS_NOTIFY,IDC_PREVIEW_SURFACE);
    layout_controls(hwnd);
}

constexpr int header_height=57;
constexpr int panel_top=header_height+14;
constexpr int content_top=panel_top+74;

// Reserve the same vertical rhythm for the native fields and their painted wells.
int routing_gap(int height) { return std::clamp((height-MIN_HEIGHT)/5+4,4,26); }

void layout_controls(HWND hwnd) {
    if (!g_state.instance_list || !g_state.preview_surface) return;
    RECT client{}; GetClientRect(hwnd,&client);
    const UINT dpi = g_state.dpi;
    const int w = MulDiv(client.right,96,static_cast<int>(dpi));
    const int h = MulDiv(client.bottom,96,static_cast<int>(dpi));
    if (w < 500 || h < 400) return;
    g_state.client_w=w; g_state.client_h=h;
    constexpr int rail_w=226, right_w=338;
    const int right_x=w-16-right_w, center_x=254, center_w=right_x-center_x-12;
    g_state.center_x=center_x; g_state.center_w=center_w; g_state.right_x=right_x;
    const int bottom=h-16;
    auto at = [&](int id,int x,int y,int width,int height) {
        auto r=inten::rect(x,y,width,height,dpi);
        MoveWindow(GetDlgItem(hwnd,id),r.left,r.top,r.right-r.left,r.bottom-r.top,FALSE);
    };
    // Set row height before measuring the visible page.
    const int bank_height=inten::px(bottom-66,dpi)-inten::px(content_top,dpi);
    const int rows=std::max(6,(bank_height+inten::px(66,dpi)-1)/inten::px(66,dpi));
    const HWND bank=g_state.instance_list;
    const auto selected=SendMessageW(bank,LB_GETCURSEL,0,0);
    RECT old_client{}, old_item{};
    GetClientRect(bank,&old_client);
    const bool visible=selected!=LB_ERR && SendMessageW(bank,LB_GETITEMRECT,selected,
        reinterpret_cast<LPARAM>(&old_item))!=LB_ERR && old_item.top>=0 && old_item.bottom<=old_client.bottom;
    SendMessageW(bank,LB_SETITEMHEIGHT,0,bank_height/rows);
    inten::bank_rail.area=inten::rect(29,content_top,rail_w-26,bottom-content_top-66,dpi);
    inten::sync_bank_rail(true);
    // Keep a visible selection in view when shrinking, respecting deliberate scrolling.
    if (visible && selected>=SendMessageW(bank,LB_GETTOPINDEX,0,0)+rows)
        SendMessageW(bank,LB_SETTOPINDEX,selected-rows+1,0);
    at(IDC_EMPTY_LIST,42,content_top+38,rail_w-52,60);
    at(IDC_NEW_INSTANCE,29,bottom-51,112,37);
    at(IDC_NEW_INSTANCE_MENU,149,bottom-51,80,37);
    const int cx=center_x+15,cw=center_w-30;
    const int preview_h=bottom-content_top-126;
    at(IDC_PREVIEW_SURFACE,cx,content_top,cw,preview_h);
    g_state.preview_bottom=content_top+preview_h;
    at(IDC_PREVIEW_TOGGLE,cx,bottom-51,132,37);
    at(IDC_STATUS,cx,bottom-112,cw,20);
    at(IDC_GUIDANCE,cx,bottom-90,cw,21);
    at(IDC_OUTPUT_DETAILS,cx+140,bottom-51,std::min(161,cw-140),37);
    const int x=right_x+17,fw=right_w-34;
    const int gap=routing_gap(h);
    at(IDC_CAMERA_HELP,x+fw-32,panel_top+10,32,32);
    at(IDC_SOURCE_LABEL,x,content_top-22,fw,19);
    if (g_state.combo_dpi!=dpi) {
        g_state.combo_dpi=dpi;
        for (HWND combo : {g_state.source_type,g_state.source_param}) {
            SendMessageW(combo,CB_SETITEMHEIGHT,static_cast<WPARAM>(-1),inten::px(26,dpi));
            SendMessageW(combo,CB_SETITEMHEIGHT,0,inten::px(30,dpi));
        }
        SendMessageW(g_state.source_param,CB_SETDROPPEDWIDTH,inten::px(460,dpi),0);
    }
    at(IDC_SOURCE_TYPE,x,content_top,fw,210);
    at(IDC_SOURCE_PARAM_LABEL,x,content_top+37+gap,fw,22);
    at(IDC_SOURCE_PARAM,x,content_top+60+gap,fw-96,210);
    at(IDC_BROWSE_SOURCE,x+fw-88,content_top+60+gap,88,32);
    at(IDC_NAME_LABEL,x,content_top+98+2*gap,fw,19);
    at(IDC_DEVICE_NAME,x+8,content_top+125+2*gap,fw-16,20);
    const int out=content_top+168+3*gap;
    const int col=(fw-16)/3;
    for(int i=0;i<3;i++) {
        at(IDC_WIDTH_LABEL+i,x+i*(col+8),out+33,col,23);
        at(IDC_WIDTH+i,x+i*(col+8)+8,out+63,col-16,20);
    }
    at(IDC_ADAPTIVE_QUALITY,x,out+101+gap,fw-150,29);
    at(IDC_USE_SIZE,x+fw-142,out+99+gap,142,32);
    at(IDC_SAVE,x,bottom-51,98,37);
    at(IDC_START_STOP,x+108,bottom-51,fw-108,37);
    COMBOBOXINFO info{sizeof(info)};
    if (GetComboBoxInfo(g_state.source_param,&info) && info.hwndItem && GetFocus()!=info.hwndItem &&
        !SendMessageW(g_state.source_param,CB_GETDROPPEDSTATE,0,0))
        SendMessageW(info.hwndItem,EM_SETSEL,0,0);
    RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_FRAME|RDW_ERASE);
}

constexpr UINT_PTR sheen_timer=407;
ULONGLONG sheen_start=0;
float sheen_progress=0;

void paint_workspace(HWND hwnd) {
    PAINTSTRUCT ps{}; HDC target=BeginPaint(hwnd,&ps);
    inten::Buffer buffer(target,ps.rcPaint);
    HDC dc=buffer.dc;
    const UINT dpi=g_state.dpi;
    const int w=g_state.client_w,h=g_state.client_h,bottom=h-16;
    auto r=[&](int x,int y,int width,int height){return inten::rect(x,y,width,height,dpi);};
    auto label=[&](const std::wstring& s,int x,int y,int width,int height,HFONT font,COLORREF color,UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS) {
        inten::text(dc,s,r(x,y,width,height),font,color,flags);
    };
    auto rule=[&](int x,int y,int length){inten::fill(dc,r(x,y,length,1),inten::seam);};
    auto heading=[&](int x,int y,int width,const wchar_t* icon,const std::wstring& title) {
        label(icon,x,y,23,29,g_state.icon_font,inten::relic);
        label(title,x+28,y,width-28,29,g_state.heading_font,inten::ivory);
    };
    if (ps.rcPaint.top < inten::px(header_height,dpi)) {
        inten::material_banner(dc,r(0,0,w,header_height));
        if (g_state.logo) DrawIconEx(dc,inten::px(17,dpi),inten::px(4,dpi),g_state.logo,
            inten::px(48,dpi),inten::px(48,dpi),0,nullptr,DI_NORMAL);
        inten::wordmark(dc,r(76,9,166,42),sheen_progress);
        inten::lamp(dc,r(261,26,5,5),inten::flare);
        int previous=SetTextCharacterExtra(dc,inten::px(2,dpi));
        label(L"VIRTUAL CAMERA STUDIO",286,12,334,32,g_state.label_font,inten::flare);
        SetTextCharacterExtra(dc,previous);
        const auto live=std::count_if(g_state.processes.begin(),g_state.processes.end(),[](const auto& entry){
            return confirmed_live(entry.second);
        });
        inten::clipped_panel(dc,r(w-237,10,218,36),inten::blackheart,RGB(143,91,62),inten::px(8,dpi));
        inten::lamp(dc,r(w-221,24,8,8),live?inten::rogue:inten::offline);
        label(std::to_wstring(live)+L"  LIVE",w-204,10,63,36,g_state.label_font,live?inten::rogue:inten::ivory);
        inten::fill(dc,r(w-146,19,1,18),inten::seam);
        label(std::to_wstring(g_state.instances.size())+(g_state.instances.size()==1?L"  CAMERA":L"  CAMERAS"),
              w-130,10,106,36,g_state.label_font,inten::ivory);
    }
    if (ps.rcPaint.bottom>inten::px(header_height,dpi)) {
        inten::fill(dc,r(0,header_height,w,h-header_height),inten::blackheart);
        for(auto p:{r(16,panel_top,226,bottom-panel_top),r(g_state.center_x,panel_top,g_state.center_w,bottom-panel_top),r(g_state.right_x,panel_top,338,bottom-panel_top)})
            inten::clipped_panel(dc,p,inten::panel,inten::seam,inten::px(9,dpi));
        heading(31,panel_top+12,195,L"\uE8B8",L"Camera bank");
        label(g_state.instances.empty()?L"Your cameras appear here":g_state.instances.size()==1?L"1 camera":L"Drag to reorder",31,panel_top+43,192,21,g_state.label_font,inten::ash);
        const int cx=g_state.center_x+15,cw=g_state.center_w-30;
        const auto* live = selected_live_format();
        if (live) {
            inten::clipped_panel(dc,r(cx,panel_top+13,73,28),inten::bloodglass,inten::rebel,inten::px(5,dpi));
            inten::lamp(dc,r(cx+10,panel_top+23,8,8),inten::rogue);
            label(L"LIVE",cx+25,panel_top+13,46,28,g_state.font,inten::ivory);
            label(output_description(*live),cx+85,panel_top+12,cw-85,29,
                  cw<316?g_state.font:g_state.heading_font,inten::ivory);
        } else heading(cx,panel_top+12,cw,L"\uE7F4",L"Viewfinder");
        label(g_state.selected_instance.empty()?L"Local preview":display_name(g_state.selected_instance),
              cx,panel_top+43,cw,21,g_state.label_font,inten::flare);
        const int x=g_state.right_x+17,fw=304;
        heading(x,panel_top+12,fw-40,L"\uE9E9",L"Signal routing");
        const int gap=routing_gap(h);
        const int out=content_top+168+3*gap;
        auto well=[&](int id,int left,int top,int width) {
            inten::clipped_panel(dc,r(left,top,width,30),inten::field,
                GetFocus()==GetDlgItem(hwnd,id)?inten::relic:inten::seam,inten::px(4,dpi));
        };
        well(IDC_DEVICE_NAME,x,content_top+120+2*gap,fw);
        const int col=(fw-16)/3;
        for(int i=0;i<3;i++) well(IDC_WIDTH+i,x+i*(col+8),out+58,col);
        rule(x,out-8,fw);
        heading(x,out,fw-86,L"\uE9D9",L"Output format");
        label(L"REQUESTED",x+fw-82,out,82,30,g_state.mono_font,inten::relic,DT_RIGHT|DT_SINGLELINE|DT_VCENTER);
        const auto problem=g_state.selected_instance.empty()||g_state.config_load_failed ? std::wstring{} : field_error(read_editor());
        if(!problem.empty()) label(problem,x,out+136+gap,fw,22,g_state.label_font,inten::danger);
        else if(editor_dirty()) label(selected_live_format()?L"Unsaved changes apply on next start":L"Unsaved changes",x,out+136+gap,fw,22,g_state.label_font,inten::flare);
        else if(g_state.saved_feedback) label(L"Camera settings saved",x,out+136+gap,fw,22,g_state.label_font,inten::flare);
        else if(!g_state.selected_instance.empty()&&!g_state.config_load_failed) {
            const bool adaptive=SendMessageW(g_state.adaptive_check,BM_GETCHECK,0,0)==BST_CHECKED;
            label(adaptive?L"Live format may adjust at startup.":L"Fixed output on next start.",
                  x,out+136+gap,fw,22,g_state.label_font,inten::ash);
        }
        rule(29,bottom-65,200);
        rule(cx,bottom-65,cw);
        rule(x,bottom-65,fw);
    }
    buffer.finish();
    EndPaint(hwnd,&ps);
}

void draw_format_label(const DRAWITEMSTRUCT& item) {
    const auto label=get_window_text_string(item.hwndItem);
    const auto split=label.find(L' ');
    auto name=label.substr(0,split);
    const auto range=label.substr(split+1);
    auto measure=[&](HFONT font,const std::wstring& text) {
        SIZE size{};
        auto old=SelectObject(item.hDC,font);
        GetTextExtentPoint32W(item.hDC,text.data(),static_cast<int>(text.size()),&size);
        SelectObject(item.hDC,old);
        return size.cx;
    };
    auto r=item.rcItem;
    FillRect(item.hDC,&r,inten::panel_brush());
    const int gap=inten::px(4,g_state.dpi);
    if(name!=L"FPS" && measure(g_state.label_font,name)+gap+measure(g_state.range_font,range)>r.right-r.left)
        name.resize(1);
    constexpr UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE;
    inten::text(item.hDC,name,r,g_state.label_font,inten::ivory,flags);
    r.left+=measure(g_state.label_font,name)+gap;
    inten::text(item.hDC,range,r,g_state.range_font,inten::ivory,flags);
}
