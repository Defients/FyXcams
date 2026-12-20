// INTEN II status and diagnostics. Read immutable launch information even
// when the operator has edited the next start's settings.
std::wstring field_error(const EditorFields& e, HWND* field=nullptr) {
    HWND current=g_state.width_edit;
    try {
        auto width=parse_number(e.width,320,7680,"Width must be 320-7680 px");
        current=g_state.height_edit;
        auto height=parse_number(e.height,240,4320,"Height must be 240-4320 px");
        if(g_state.output_format==fyxcam::PixelFormat::nv12 && (width%2 || height%2)) {
            current=width%2?g_state.width_edit:g_state.height_edit;
            throw fyxcam::ConfigError("NV12 needs even width and height");
        }
        current=g_state.fps_edit;
        parse_number(e.fps,1,120,"Enter a frame rate from 1 to 120 FPS");
    } catch(const fyxcam::ConfigError& err) {
        if(field) *field=current;
        std::string text=err.what();
        return {text.begin(),text.end()};
    }
    return {};
}

bool guide_enabled() {
    try { return !std::filesystem::exists(instances_root().parent_path()/L"guide-hidden"); }
    catch(...) {return true;}
}

bool guide_visible=true;

void toggle_guide() {
    try {
        auto path=instances_root().parent_path()/L"guide-hidden";
        if(guide_visible) {
            std::filesystem::create_directories(path.parent_path());
            std::ofstream flag(path,std::ios::app);
            if(!flag) throw std::runtime_error("guide");
        } else std::filesystem::remove(path);
        guide_visible=!guide_visible;
        update_status();
    } catch(...) {notice(g_state.hwnd,L"Cannot save the guide preference.",L"Guide",MB_OK|MB_ICONWARNING);}
}

std::wstring next_step() {
    if(g_state.selected_instance.empty()) return !guide_visible?L"":L"New cam  →  Source  →  Preview  →  Start";
    if(g_state.config_load_failed) return L"Actions → Open camera folder";
    if(!is_instance_running(g_state.selected_instance)) {
        if(const auto problem=field_error(read_editor()); !problem.empty()) return problem;
        if(g_state.preview_active) return guide_visible ? L"Local only · Start camera to share" : L"Local preview only";
    }
    const auto it=g_state.processes.find(g_state.selected_instance);
    if(it!=g_state.processes.end()) {
        const auto& tracked=it->second;
        if(confirmed_live(tracked))
            return tracked.feed_hidden ? L"Feed hidden · Camera stays live" : L"Hide feed keeps the camera live";
        if(tracked.process_handle) return tracked.stop_deadline ? L"Stopping camera…" : L"Waiting for camera signal…";
        if(tracked.exit_code==5) return L"Source lost · Choose again in Browse";
        if(tracked.exit_code) return L"Saved · Open Output details for help";
    }
    if(g_state.follow && (!g_state.draft_binding ||
        !GetPropW(reinterpret_cast<HWND>(g_state.draft_binding->proof.hwnd),g_state.draft_binding->proof.key)))
        return L"Choose this window again in Browse";
    if(!guide_visible) return L"";
    if(g_state.follow) return L"Preview first · All tabs in this window";
    return L"Choose a source, then Start preview";
}

std::wstring failure_detail(const TrackedProcess& t) {
    using fyxcam::LaunchStage;
    if(t.timed_out) return L"No live frame in 30 seconds. Check the source, then retry.";
    if(t.exit_code==5) return L"The source closed or changed. Choose it again in Browse.";
    if(!t.launch || !t.exit_code) return {};
    auto& data=*t.launch->data;
    std::wstring text;
    switch(data.current()) {
    case LaunchStage::snapshot: text=L"Settings could not be verified. Reload in Actions."; break;
    case LaunchStage::target: text=L"Window changed. Select it again in Browse."; break;
    case LaunchStage::probe: text=L"Startup probe failed. Try fixed output."; break;
    case LaunchStage::transport: text=L"Check whether another process owns this output."; break;
    case LaunchStage::capture: text=data.failure==E_ACCESSDENIED ?
        L"Access denied. Review permissions and reselect the source." : L"Capture failed. Check the selected source in Preview."; break;
    case LaunchStage::registration: text=L"Registration failed. Check Camera setup and camera access."; break;
    default: text=L"Capture stopped unexpectedly. Check Actions → Open camera logs."; break;
    }
    wchar_t code[80]{};
    if(FAILED(data.failure)) swprintf_s(code,L"  HRESULT 0x%08lX",data.failure);
    return text+code+L"  Exit "+std::to_wstring(t.exit_code);
}

bool copy_name(const std::wstring& name) {
    const auto bytes=(name.size()+1)*sizeof(wchar_t);
    HGLOBAL buffer=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(!buffer) return false;
    void* dest=GlobalLock(buffer);
    if(dest) {
        memcpy(dest,name.c_str(),bytes);
        GlobalUnlock(buffer);
        if(OpenClipboard(g_state.hwnd)) {
            bool sent=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,buffer);
            CloseClipboard();
            if(sent) return true;
        }
    }
    GlobalFree(buffer);
    return false;
}

void show_output() {
    const auto& id=g_state.selected_instance;
    if(id.empty()) {
        notice(g_state.hwnd,L"New cam → Choose source → Start preview → Start camera.\n\nPreview stays local. Use Output details after starting to check a receiver.\n\nUse the title bar menu to hide or replay guidance.",L"Quick start",MB_OK);
        return;
    }
    const auto it=g_state.processes.find(id);
    const auto* t=it!=g_state.processes.end() ? &it->second : nullptr;
    std::wstring name=t && t->process_handle ? t->launched_name : display_name(id);
    std::wstring detail=L"Configured name   "+name;
    if(t && confirmed_live(*t)) {
        auto devices=fyxcam::capture::enumerate_webcam_devices();
        auto system_name=name+L" (Windows Virtual Camera)";
        auto count=std::count(devices.begin(),devices.end(),system_name);
        if(count==1) {
            name=system_name;
            detail=L"Listed by name   "+name;
        } else detail+=count>1 ? L"\nDuplicate names. Verify content before sharing." :
            L"\nListing unconfirmed. Check Manage cameras.";
        detail+=L"\nRequested   "+std::to_wstring(t->requested.width)+L" × "+std::to_wstring(t->requested.height)+
            L" / "+std::to_wstring(t->requested.fps)+L" FPS\nLive format   "+output_description(*t->live_format);
        auto& data=*t->launch->data;
        if(data.current()==fyxcam::LaunchStage::running) {
            if(!t->requested.adaptive) detail+=L"\nAdaptive off";
            else if(!data.estimate) detail+=L"\nStartup estimate unavailable. Requested format retained.";
            else {
                wchar_t cost[128]{};
                swprintf_s(cost,L"  ·  %.2f ms estimated / %.2f ms budget",data.estimate,data.budget);
                detail+=data.adjusted ? L"\nAdjusted at startup for frame cost" : L"\nStartup format retained";
                detail+=cost;
            }
        }
    } else if(t && t->exit_code) detail+=L"\n"+failure_detail(*t);
    const auto editor=read_editor();
    if(editor.source_type==1) {
        detail+=editor.follow ? L"\n\nFollow shares everything in the chosen window, including new tabs. Reopen Browse after closure." :
            L"\n\nMatch ignores case. One exact title wins, otherwise one partial match is required. Changing a rule match stops sharing.";
        detail+=L"\nBrowse follows a window. Typing a title creates a rule.";
    }
    detail+=L"\n\nStart with harmless moving content. Open Manage cameras, choose this name and check motion. Repeat in the receiving app. LIVE shows local production only. Hiding the feed keeps output on.";
    const auto action=StudioDialog{L"Output details",detail,
        {{IDYES,L"Copy name"},{IDNO,L"Manage cameras"},{IDCANCEL,L"Close"}},MB_ICONINFORMATION}.show(g_state.hwnd);
    if(action==IDYES && !copy_name(name)) notice(g_state.hwnd,L"Clipboard unavailable. Try again.",L"Copy name",MB_OK);
    if(action==IDNO && reinterpret_cast<INT_PTR>(ShellExecuteW(g_state.hwnd,L"open",L"ms-settings:camera",nullptr,nullptr,SW_SHOWNORMAL))<=32)
        notice(g_state.hwnd,L"Open Windows Settings → Bluetooth & devices → Cameras.",L"Manage cameras",MB_OK);
}
