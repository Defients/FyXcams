// Exercise the production Win32 editor against a private, temporary camera bank.
// Never run wWinMain, start a capture device or register a camera in this test.
#include "fyxcam/common/paths.hpp"
#include <windows.h>
#include <cstdio>
namespace fyxcam {
static const auto scratch=std::filesystem::temp_directory_path()/
    (L"FyXcams-studio-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
AppPaths fixture_paths(const std::wstring& id) {
    AppPaths paths;
    paths.local_root=scratch;
    paths.instance_root=scratch/L"instances"/id;
    paths.config_file=paths.instance_root/L"config.json";
    return paths;
}
}
#define resolve_app_paths fixture_paths
#include "../src/controller/src/main.cpp"
#undef resolve_app_paths
#define REQUIRE(x) do {if(!(x)){std::printf("FAIL %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(int argc,char** argv) {
    REQUIRE(std::filesystem::create_directory(fyxcam::scratch));
    struct Cleanup {
        ~Cleanup(){std::error_code ec; std::filesystem::remove_all(fyxcam::scratch,ec);}
    } cleanup;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    inten::Artwork art;
    REQUIRE(inten::embedded_wordmark);
    Gdiplus::Color ruby,gold,clear;
    REQUIRE(inten::embedded_wordmark->GetPixel(185,390,&ruby)==Gdiplus::Ok);
    REQUIRE(inten::embedded_wordmark->GetPixel(820,320,&gold)==Gdiplus::Ok);
    REQUIRE(inten::embedded_wordmark->GetPixel(0,0,&clear)==Gdiplus::Ok);
    REQUIRE(ruby.GetA()==255 && ruby.GetR()>ruby.GetG()*2 && ruby.GetR()>ruby.GetB()*2);
    REQUIRE(gold.GetA()==255 && gold.GetR()>gold.GetB() && gold.GetG()>gold.GetB());
    REQUIRE(clear.GetA()==0);
    std::puts("PASS embedded metallic wordmark: ruby, gold and transparent margin");
    for(UINT dpi:{96,120,144,168,192}) {
        const int width=MulDiv(186,dpi,96),height=MulDiv(54,dpi,96);
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=width;
        info.bmiHeader.biHeight=-height;
        info.bmiHeader.biPlanes=1;
        info.bmiHeader.biBitCount=32;
        void* pixels=nullptr;
        HDC dc=CreateCompatibleDC(nullptr);
        auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        REQUIRE(dc && bitmap && pixels);
        auto original=SelectObject(dc,bitmap);
        RECT bg{0,0,width,height};
        FillRect(dc,&bg,inten::panel_brush());
        const auto mark=inten::rect(10,5,166,42,dpi);
        inten::wordmark(dc,mark,0);
        GdiFlush();
        int red_count=0,gold_count=0;
        for(int y=mark.top;y<mark.bottom;y++) for(int x=mark.left;x<mark.right;x++) {
            const auto color=GetPixel(dc,x,y);
            const int r=GetRValue(color),g=GetGValue(color),b=GetBValue(color);
            red_count+=r>100 && r>2*g && r>2*b;
            gold_count+=r>140 && g>90 && r>b+30 && g>b;
        }
        REQUIRE(red_count>25 && gold_count>100);
        REQUIRE(GetPixel(dc,0,0)==GetPixel(dc,width-1,0));
        if(argc==2 && std::string(argv[1])=="--render") {
            BITMAPFILEHEADER fh{};
            fh.bfType=0x4d42;fh.bfOffBits=sizeof(fh)+sizeof(info.bmiHeader);
            fh.bfSize=fh.bfOffBits+width*height*4;
            FILE* out{};
            const auto name=std::string("wordmark-")+std::to_string(dpi)+".bmp";
            REQUIRE(!fopen_s(&out,name.c_str(),"wb"));
            fwrite(&fh,sizeof(fh),1,out);fwrite(&info.bmiHeader,sizeof(info.bmiHeader),1,out);
            fwrite(pixels,4,static_cast<size_t>(width)*height,out);fclose(out);
        }
        SelectObject(dc,original);DeleteObject(bitmap);DeleteDC(dc);
    }
    std::puts("PASS native wordmark rendering at 100-200% DPI");

    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    WNDCLASSW wc{};
    wc.lpfnWndProc=window_proc;
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"FyxIsolatedStudio";
    REQUIRE(RegisterClassW(&wc));
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"Fixture",WINDOW_STYLE,
        0,0,970,680,nullptr,nullptr,wc.hInstance,nullptr);
    REQUIRE(hwnd && g_state.instances.empty());
    create_new_instance();
    REQUIRE(g_state.selected_instance==L"cam1" && !editor_dirty());
    create_new_instance();
    REQUIRE(g_state.selected_instance==L"cam2" && g_state.instances.size()==2);
    for(auto text:{L"0",L"-1",L"",L"121",L"30.5",L"42949672960"}) {
        SetWindowTextW(g_state.fps_edit,text);
        REQUIRE(editor_dirty() && !field_error(read_editor()).empty());
        REQUIRE(!save_fields(L"cam2"));
        REQUIRE(fyxcam::load_config_file(fyxcam::fixture_paths(L"cam2").config_file).output.fps==60);
    }
    for(auto text:{L"1",L"120",L"60"}) {
        SetWindowTextW(g_state.fps_edit,text);
        REQUIRE(field_error(read_editor()).empty());
    }
    REQUIRE(!editor_dirty());
    const std::wstring longName=std::wstring(350,L'x')+L"e\u0301 \u05d0 \U0001f600 &";
    REQUIRE(follow_label(longName,longName)==L"Following window");
    REQUIRE(follow_label(longName,longName+L"B").ends_with(longName+L"B"));
    REQUIRE(follow_label(longName,L"").ends_with(L"Untitled window"));
    REQUIRE(follow_label(longName,{}).starts_with(L"Window unavailable"));
    REQUIRE(follow_label(L"A",L"a").ends_with(L"a"));
    for(UINT scale:{96,120,144,168,192}) {
        REQUIRE(marquee_offset(600,120,scale)==0);
        REQUIRE(marquee_offset(1600,120,scale)==MulDiv(44,scale,96) ||
                marquee_offset(1600,120,scale)==MulDiv(44,scale,96)-1);
        REQUIRE(marquee_offset(100000,120,scale)==120);
        REQUIRE(marquee_offset(10000,0,scale)==0);
        for(ULONGLONG i=600;i<5000;i+=16)
            REQUIRE(marquee_offset(i+16,120,scale)>=marquee_offset(i,120,scale));
    }
    std::puts("PASS marquee delay, monotonic one-pass motion, endpoint and scale");

    EditorFields untrusted;
    untrusted.source_type=2;
    REQUIRE(!may_resume(untrusted));
    untrusted.source_type=0;
    REQUIRE(!may_resume(untrusted));
    // Real hidden picker, synthetic tile, simulated active preview and counted restart.
    // Position the empty controller off desktop. Never acquire any media.
    SetWindowPos(hwnd,nullptr,-24000,-24000,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    static int starts=0;
    auto resume=[] { ++starts; };
    auto initial=read_editor();
    if(!initial.monitor_device.empty()) {
        const auto dims=resolve_display(initial).size.aligned_for(g_state.output_format);
        if(dims.supported_output()) {
            set_edit_number(g_state.width_edit,dims.width);
            set_edit_number(g_state.height_edit,dims.height);
            const auto equal=read_editor();
            use_source_size(true);
            REQUIRE(read_editor()==equal);
            SetWindowTextW(g_state.width_edit,L"0");
            use_source_size(true);
            REQUIRE(read_editor().width==L"0");
            set_edit_number(g_state.width_edit,dims.width);
            for(int trial=0;trial<91;++trial) {
                g_state.preview_active=trial!=90;
                browse_for_source();
                REQUIRE(pending_browse && !g_state.preview_active);
                auto generation=browse_generation;
                HWND picker=GetWindow(hwnd,GW_ENABLEDPOPUP);
                if(!picker || picker==hwnd) picker=FindWindowW(L"FyxCamSourcePickerWindow",nullptr);
                DWORD pid{};
                GetWindowThreadProcessId(picker,&pid);
                REQUIRE(picker && pid==GetCurrentProcessId() && GetWindow(picker,GW_OWNER)==hwnd);
                if(trial>=50 && trial<70) SendMessageW(picker,WM_COMMAND,MAKEWPARAM(1000,BN_CLICKED),0);
                else if(trial%2) {
                    MSG escape{picker,WM_KEYDOWN,VK_ESCAPE};
                    REQUIRE(fyxcam::controller::source_picker_process_message(escape));
                } else SendMessageW(picker,WM_CLOSE,0,0);
                REQUIRE(pending_browse && pending_browse->result==(trial>=50 && trial<70?PickerResult::selected:PickerResult::cancelled));
                finish_picker(reinterpret_cast<void*>(generation),PickerResult::open_failed,{});
                if(trial>=70 && trial<90) stop_preview();
                continue_browse(resume);
                continue_browse(resume);
                REQUIRE(starts==std::min(trial+1,70) && !pending_browse);
            }
            std::puts("PASS 50 cancels, 20 selects, 20 stale returns, preview off, equal and invalid sizes (synthetic restart)");
        }
    }
    ShowWindow(hwnd,SW_HIDE);
    load_fields(L"cam2");
    move_camera(g_state.instance_list,1,0);
    REQUIRE(g_state.instances.front()==L"cam2");
    move_camera(g_state.instance_list,0,2);
    REQUIRE(g_state.instances.front()==L"cam1");
    const auto cam=fyxcam::fixture_paths(L"cam2").config_file;
    auto saved=fyxcam::load_config_file(cam);
    saved.source.type=fyxcam::CaptureSourceType::window;
    saved.source.window.follow=true;
    saved.source.window.title_hint=L"Retired fixture";
    fyxcam::save_config_file(cam,saved);
    load_fields(L"cam2");
    REQUIRE(read_editor().follow && !g_state.draft_binding && !editor_dirty());
    bool refused=false;
    try { (void)build_preview_config(); } catch(const fyxcam::ConfigError&) {refused=true;}
    REQUIRE(refused);
    SetWindowTextW(g_state.source_param,L"Manual fixture");
    SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(IDC_SOURCE_PARAM,CBN_EDITCHANGE),0);
    REQUIRE(!read_editor().follow && editor_dirty() && save_fields(L"cam2"));
    REQUIRE(!fyxcam::load_config_file(cam).source.window.follow);
    toggle_guide();
    REQUIRE(!guide_enabled());
    toggle_guide();
    REQUIRE(guide_enabled());
    for(UINT dpi:{96,120,144,168,192}) {
        for(auto work:{RECT{-1024,-80,-30,700},RECT{40,0,450,360},RECT{0,40,1920,1080}}) {
            auto fit=fyxcam::controller::fit_picker(work,-1500,1800,inten::px(900,dpi),inten::px(600,dpi));
            REQUIRE(fit.left>=work.left && fit.top>=work.top && fit.bottom<=work.bottom && fit.right<=work.right);
        }
        release_fonts();
        g_state.dpi=dpi;
        create_fonts(hwnd);
        LOGFONTW heavy{},light{};
        REQUIRE(GetObjectW(g_state.label_font,sizeof(heavy),&heavy));
        REQUIRE(GetObjectW(g_state.range_font,sizeof(light),&light));
        REQUIRE(heavy.lfWeight==600 && light.lfWeight==400);
        const int badge=inten::px(32,dpi);
        const auto normal=camera_help_pixels(badge,badge,false,false,false,false,false);
        const auto hover=camera_help_pixels(badge,badge,true,false,false,false,false);
        const auto pressed=camera_help_pixels(badge,badge,true,true,false,false,false);
        const auto focus=camera_help_pixels(badge,badge,true,false,false,true,false);
        const auto disabled=camera_help_pixels(badge,badge,false,false,true,false,false);
        const auto highContrast=camera_help_pixels(badge,badge,false,false,false,false,true);
        REQUIRE(normal.size()==static_cast<size_t>(badge)*badge);
        REQUIRE(normal!=hover && hover!=pressed && hover!=focus && normal!=disabled);
        REQUIRE(highContrast.size()==normal.size());
        REQUIRE(normal.front()==normal.back());
        REQUIRE(normal[badge*(badge/2)+badge/2]!=normal.front());
        if(argc==2 && std::string(argv[1])=="--render") {
            const std::array<const std::vector<std::uint32_t>*,6> variants{&normal,&hover,&pressed,&focus,&disabled,&highContrast};
            std::vector<std::uint32_t> strip(static_cast<size_t>(badge)*badge*variants.size());
            for(int y=0;y<badge;++y) for(size_t i=0;i<variants.size();++i)
                std::copy_n(variants[i]->data()+y*badge,badge,strip.data()+(y*variants.size()+i)*badge);
            auto info=inten::material_info(badge*static_cast<int>(variants.size()),badge);
            BITMAPFILEHEADER file{};
            file.bfType=0x4d42;
            file.bfOffBits=sizeof(file)+sizeof(info.bmiHeader);
            file.bfSize=file.bfOffBits+static_cast<DWORD>(strip.size()*4);
            FILE* out{};
            const auto name=std::string("info-")+std::to_string(dpi)+".bmp";
            REQUIRE(!fopen_s(&out,name.c_str(),"wb"));
            fwrite(&file,sizeof(file),1,out);
            fwrite(&info.bmiHeader,sizeof(info.bmiHeader),1,out);
            fwrite(strip.data(),4,strip.size(),out);
            fclose(out);
        }

        HDC dc=CreateCompatibleDC(nullptr);
        BITMAPINFO info{};
        auto& header=info.bmiHeader;
        header.biSize=sizeof(header);
        header.biWidth=inten::px(312,dpi);
        header.biHeight=-inten::px(28,dpi);
        header.biPlanes=1;
        header.biBitCount=32;
        void* data{};
        auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&data,nullptr,0);
        REQUIRE(bitmap);
        auto original=SelectObject(dc,bitmap);
        RECT bg{0,0,header.biWidth,-header.biHeight};
        FillRect(dc,&bg,inten::panel_brush());
        for(int i=0;i<3;++i) {
            DRAWITEMSTRUCT item{};
            item.hDC=dc;
            item.hwndItem=GetDlgItem(hwnd,IDC_WIDTH_LABEL+i);
            item.rcItem=inten::rect(4+104*i,2,96,23,dpi);
            draw_format_label(item);
            auto label=get_window_text_string(item.hwndItem);
            auto range=label.substr(label.find(L' ')+1);
            SIZE a{},b{};
            auto old=SelectObject(dc,g_state.label_font);
            GetTextExtentPoint32W(dc,label.c_str(),i==2?3:1,&a);
            SelectObject(dc,g_state.range_font);
            GetTextExtentPoint32W(dc,range.c_str(),int(range.size()),&b);
            SelectObject(dc,old);
            REQUIRE(a.cx+b.cx+inten::px(4,dpi)<=inten::px(96,dpi));
            std::printf("dpi=%u field=%d compact_width=%ld height=%ld available=%dx%d\n",dpi,i,
                a.cx+b.cx+inten::px(4,dpi),std::max(a.cy,b.cy),inten::px(96,dpi),inten::px(23,dpi));
            REQUIRE(std::max(a.cy,b.cy)<=inten::px(23,dpi));
        }
        if(argc==2 && std::string(argv[1])=="--render") {
            GdiFlush();
            auto file=std::string("labels-")+std::to_string(dpi)+".bmp";
            FILE* out{};
            REQUIRE(!fopen_s(&out,file.c_str(),"wb"));
            BITMAPFILEHEADER fh{};
            fh.bfType=0x4d42;
            fh.bfOffBits=sizeof(fh)+sizeof(header);
            fh.bfSize=fh.bfOffBits+header.biWidth*(-header.biHeight)*4;
            fwrite(&fh,sizeof(fh),1,out);
            fwrite(&header,sizeof(header),1,out);
            fwrite(data,fh.bfSize-fh.bfOffBits,1,out);
            fclose(out);
        }
        SelectObject(dc,original);
        DeleteObject(bitmap);
        DeleteDC(dc);
        SetWindowPos(hwnd,nullptr,0,0,inten::px(920,dpi)+16,inten::px(600,dpi)+39,SWP_NOMOVE|SWP_NOZORDER);
        layout_controls(hwnd);
        RECT client{},one{},two{},overlap{};
        GetClientRect(hwnd,&client);
        MapWindowPoints(hwnd,nullptr,reinterpret_cast<POINT*>(&client),2);
        GetWindowRect(GetDlgItem(hwnd,IDC_CAMERA_HELP),&one);
        GetWindowRect(GetDlgItem(hwnd,IDC_SOURCE_LABEL),&two);
        REQUIRE(one.right<=client.right && one.top>=client.top && one.bottom<=two.top);
        GetWindowRect(g_state.preview_toggle,&one);
        GetWindowRect(GetDlgItem(hwnd,IDC_OUTPUT_DETAILS),&two);
        REQUIRE(!IntersectRect(&overlap,&one,&two));
        REQUIRE(two.right<=client.right && two.bottom<=client.bottom && one.left>=client.left);
        GetWindowRect(g_state.preview_surface,&one);
        GetWindowRect(GetDlgItem(hwnd,IDC_GUIDANCE),&two);
        REQUIRE(one.bottom<=two.top);
    }
    // Observe actual WM_PAINT frames before presentation, without WM_PRINT
    // (which would repaint over any failure before the assertion).
    SetWindowPos(hwnd,nullptr,-24000,-24000,970,680,SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    HWND scroll=g_state.instance_list, rail=inten::bank_rail.rail;
    REQUIRE(rail && !(GetWindowLongPtrW(scroll,GWL_STYLE)&WS_VSCROLL));
    SendMessageW(scroll,LB_RESETCONTENT,0,0);
    REQUIRE(!IsWindowVisible(rail));
    for(int i=0;i<48;++i) SendMessageW(scroll,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Fixture row"));
    REQUIRE(IsWindowVisible(rail));
    RECT items{},strip{};
    GetWindowRect(scroll,&items); GetWindowRect(rail,&strip);
    REQUIRE(items.right==strip.left && items.top==strip.top && items.bottom==strip.bottom);
    if(!inten::scrollbar_high_contrast()) {
        static int frames=0, bad=0;
        inten::rail_frame_probe=[](HDC dc,RECT area){
            ++frames;
            const auto bar=inten::rail_geometry(inten::bank_rail.rail);
            if(GetPixel(dc,area.right-2,area.bottom/2)!=inten::rail_track) ++bad;
            const auto color=GetPixel(dc,area.right/2,bar.xyThumbTop+5);
            if(frames==1) std::printf("track=%x thumb=%x size=%ld x %ld\n",GetPixel(dc,area.right-2,area.bottom/2),color,area.right,area.bottom);
            if(GetRValue(color)<100 || GetGValue(color)>90 || GetBValue(color)>100) ++bad;
        };
        const int x=(strip.right-strip.left)/2;
        const int h=strip.bottom-strip.top;
        SendMessageW(scroll,LB_SETTOPINDEX,0,0);
        UpdateWindow(rail);
        auto bar=inten::rail_geometry(rail);
        SendMessageW(rail,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,(bar.xyThumbTop+bar.xyThumbBottom)/2));
        REQUIRE(GetCapture()==rail && inten::bank_rail.input.pressed==3);
        for(int i=1;i<=40;++i) {
            SendMessageW(rail,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x,h*i/40));
            UpdateWindow(rail);
        }
        const auto last=SendMessageW(scroll,LB_GETTOPINDEX,0,0);
        REQUIRE(last>30);
        SendMessageW(rail,WM_LBUTTONUP,0,MAKELPARAM(x,h));
        REQUIRE(GetCapture()!=rail);
        SendMessageW(rail,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,5));
        REQUIRE(SendMessageW(scroll,LB_GETTOPINDEX,0,0)<last);
        SendMessageW(rail,WM_CANCELMODE,0,0);
        REQUIRE(GetCapture()!=rail);
        const auto start=SendMessageW(scroll,LB_GETTOPINDEX,0,0);
        LRESULT halfway=start;
        UINT lines=3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
        for(int i=0;i<24;++i) {
            SendMessageW(i%2?scroll:rail,WM_MOUSEWHEEL,MAKEWPARAM(0,i<12?WHEEL_DELTA:-WHEEL_DELTA),0);
            UpdateWindow(rail);
            REQUIRE(!(GetWindowLongPtrW(scroll,GWL_STYLE)&WS_VSCROLL));
            REQUIRE(GetScrollPos(rail,SB_CTL)==SendMessageW(scroll,LB_GETTOPINDEX,0,0));
            if(i==11) halfway=SendMessageW(scroll,LB_GETTOPINDEX,0,0);
        }
        std::printf("Rail frames %d, bad samples %d\n",frames,bad);
        REQUIRE(frames>=64 && bad==0);
        if(lines) REQUIRE(halfway<start && SendMessageW(scroll,LB_GETTOPINDEX,0,0)>halfway);
        inten::rail_frame_probe=nullptr;
        const auto original=inten::bank_rail.area;
        inten::bank_rail.area.bottom=original.top+50*int(SendMessageW(scroll,LB_GETITEMHEIGHT,0,0));
        inten::sync_bank_rail(true);
        REQUIRE(!IsWindowVisible(rail));
        inten::bank_rail.area=original;
        inten::sync_bank_rail(true);
        REQUIRE(IsWindowVisible(rail));
        SendMessageW(scroll,LB_SETTOPINDEX,0,0);
        bar=inten::rail_geometry(rail);
        SendMessageW(rail,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,bar.xyThumbBottom+3));
        REQUIRE(SendMessageW(scroll,LB_GETTOPINDEX,0,0)>1);
        SendMessageW(rail,WM_LBUTTONUP,0,0);
    }
    SendMessageW(scroll,LB_RESETCONTENT,0,0);
    REQUIRE(!IsWindowVisible(rail));
    DestroyWindow(hwnd);
    std::puts("PASS isolated studio, validation, reorder, caption disclosure, 600/400 type metrics and button bounds at 5 logical scales");
    return 0;
}
