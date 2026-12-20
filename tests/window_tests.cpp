#include <windows.h>
#include <cstdio>
#include <string>
#include "fyxcam/common/config.hpp"
#include "fyxcam/common/launch.hpp"
#include "fyxcam/capture/capture_session.hpp"
#include "../src/controller/src/memory_frame_writer.hpp"
using namespace fyxcam;

// A and B intentionally have the same process, thread and class. The test
// uses a separate process so host exclusion and cross-process checks are real.
static HWND first, second;
static LRESULT CALLBACK fixture(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_APP) {
        SetWindowTextW(w, wp==0 ? L"FyxFixture-81A6-old" : wp==1 ? L"FyxFixture-81A6-new" : L"");
        return 1;
    }
    if (msg==WM_APP+1) { DestroyWindow(w); return 1; }
    if (msg==WM_CLOSE) { PostQuitMessage(0); return 0; }
    if (msg==WM_TIMER) { InvalidateRect(w,nullptr,FALSE); return 0; }
    if (msg==WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC dc=BeginPaint(w,&ps);
        RECT r{}; GetClientRect(w,&r);
        HBRUSH brush=CreateSolidBrush(w==first?RGB(240,10,10):w==second?RGB(10,10,240):RGB(10,240,10));
        FillRect(dc,&r,brush); DeleteObject(brush);
        auto counter=std::to_wstring(GetTickCount64()/500);
        TextOutW(dc,4,4,counter.c_str(),static_cast<int>(counter.size()));
        r.right/=4;
        if ((GetTickCount64()/500)%2) FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        EndPaint(w,&ps);
        return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
static int host() {
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"FyxFixture-81A6"; wc.lpfnWndProc=fixture;
    if (!RegisterClassW(&wc)) return 1;
    auto make=[&](int x,const wchar_t* name){
        auto w=CreateWindowExW(WS_EX_NOACTIVATE,wc.lpszClassName,name,
            WS_OVERLAPPEDWINDOW|WS_VISIBLE,x,60,320,360,nullptr,nullptr,wc.hInstance,nullptr);
        SetTimer(w,1,100,nullptr); return w;
    };
    first=make(10,L"FyxFixture-81A6-old");
    second=make(350,L"FyxFixture-81A6-decoy");
    make(690,L"FyxGreen-81A6-C");
    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) DispatchMessageW(&msg);
    return 0;
}
#define CHECK(x) do {if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}} while(false)
int wmain(int argc,wchar_t** argv) {
    if(argc==3 && wcscmp(argv[1],L"--child")==0) {
        Launch child;
        child.map(reinterpret_cast<HANDLE>(std::wcstoull(argv[2],nullptr,10)));
        auto frozen=parse_config_json(child.data->snapshot);
        child.accept(frozen);
        try { child.accept(frozen); return 7; } catch(const ConfigError&) {}
        if(frozen.output.fps==1) return 0;
        frozen.output.width=240; frozen.output.height=270;
        controller::MemoryFrameWriter writer;
        std::wstring problem;
        auto session=capture::create_capture_session(frozen,writer,problem);
        CHECK(session);
        auto start=GetTickCount64();
        auto hr=session->start();
        if(FAILED(hr)) {
            std::printf("WGC failed 0x%08lX\n",hr);
            std::fwprintf(stderr,L"%ls\n",session->last_error().c_str());
            auto why=session->last_error();
            WideCharToMultiByte(CP_UTF8,0,why.c_str(),-1,child.data->snapshot,512,nullptr,nullptr);
            return hr;
        }
        std::vector<uint8_t> frame;
        unsigned width{},height{},changes=0;
        int prev=-1;
        while(GetTickCount64()-start < 5000 && changes<2) {
            Sleep(10);
            if(!writer.grab_frame(frame,width,height)) continue;
            CHECK(width==240 && height==270);
            auto center=(width*(height/2)+width/2)*4;
            CHECK(frame.at(center+2)>150 && frame.at(center)<80);
            int left=frame.at(center-(width/3)*4)>150;
            if(prev<0) std::printf("first A %llu ms\n",GetTickCount64()-start);
            if(prev>=0 && left!=prev) ++changes;
            prev=left;
        }
        session->stop();
        CHECK(changes>=2);
        return 0;
    }
    if(argc>1 && wcscmp(argv[1],L"--host")==0) return host();
    if(argc>1 && wcscmp(argv[1],L"--stress") && wcscmp(argv[1],L"--wgc")) return 2;
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    wchar_t args[]=L"fixture --host";
    CHECK(CreateProcessW(argv[0],args,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi));
    struct Cleanup {
        PROCESS_INFORMATION pi;
        ~Cleanup(){
            PostThreadMessageW(pi.dwThreadId,WM_QUIT,0,0);
            if(WaitForSingleObject(pi.hProcess,1000)==WAIT_TIMEOUT) TerminateProcess(pi.hProcess,1);
            CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
        }
    } cleanup{pi};
    HWND a{},b{};
    for (int i=0;i<150 && (!a||!b);++i) {
        Sleep(20);
        auto find=[&](const wchar_t* name) {
            auto w=FindWindowW(L"FyxFixture-81A6",name);
            DWORD pid{}; GetWindowThreadProcessId(w,&pid);
            return pid==pi.dwProcessId?w:nullptr;
        };
        a=find(L"FyxFixture-81A6-old"); b=find(L"FyxFixture-81A6-decoy");
    }
    CHECK(a && b);
    WindowSourceConfig cfg;
    cfg.hwnd=reinterpret_cast<uintptr_t>(a);
    cfg.title_hint=L"FyxFixture-81A6-old";
    std::wstring error;
    CHECK(!resolve_window(cfg,error));
    cfg.follow=true;
    cfg.binding=bind_window(a);
    CHECK(cfg.binding);
    CHECK(resolve_window(cfg,error)==a);
    SendMessageW(a,WM_APP,1,0);
    CHECK(resolve_window(cfg,error)==a);
    SendMessageW(b,WM_APP,0,0);
    CHECK(resolve_window(cfg,error)==a);
    static_assert(preview_extent({1280,1440}).width==240);
    static_assert(preview_extent({1920,1080}).width==480);
    static_assert(preview_extent({1024,768}).width==360);
    static_assert(preview_extent({1080,1920}).width==152);
    static_assert(preview_extent({7680,240}).height==16);
    auto config=InstanceConfig::make_default(L"fid");
    config.source.type=CaptureSourceType::window;
    config.source.window=cfg;
    const bool graphics=argc>1 && wcscmp(argv[1],L"--wgc")==0;
    config.output={1280,1440,graphics?10u:1u,PixelFormat::bgra32,false};
    auto saved=config_to_json(config);
    auto restored=parse_config_json(saved);
    CHECK(!restored.source.window.hwnd && restored.source.window.follow);
    CHECK(!resolve_window(restored.source.window,error));
    CHECK(config_to_json(restored)==saved);
    CHECK(saved.find("\"titleHint\": \"\"")!=std::string::npos);
    auto legacy=parse_config_json(R"({"schemaVersion":1,"instanceId":"fid","source":{"type":"window","window":{"hwnd":123,"titleHint":"old"}}})");
    CHECK(legacy.source.window.follow && !resolve_window(legacy.source.window,error));
    for(unsigned trial=0;trial<100;++trial) {
        Launch challenge;
        challenge.create(config);
        auto input=parse_config_json(saved);
        challenge.data->child=GetCurrentProcessId();
        switch((trial*37+19)%5) {
        case 0: challenge.data->child+=trial+1; break;
        case 1: challenge.data->claimed=1; break;
        case 2: challenge.data->snapshot[0]='X'; break;
        case 3: challenge.data->proof.created+=trial+1; break;
        default: input.output.width+=2*(trial+1); break;
        }
        bool rejected=false;
        try { challenge.accept(input); } catch(const ConfigError&) { rejected=true; }
        CHECK(rejected);
    }
    std::puts("PASS 100 launch mutations (wrong process, replay, snapshot, proof, output)");
    Launch mismatch;
    mismatch.create(config);
    mismatch.data->child=GetCurrentProcessId();
    restored.output.width=1024;
    try { mismatch.accept(restored); return 8; } catch(const ConfigError&) {}
    const int rounds=argc>2?_wtoi(argv[2]):1;
    CHECK(rounds>0 && rounds<=100);
    const auto timer=GetTickCount64();
    for(int trial=0;trial<rounds;++trial) {
        Launch parent;
        parent.create(config);
        std::wstring cmd=L"worker --child "+std::to_wstring(reinterpret_cast<uintptr_t>(parent.handle));
        PROCESS_INFORMATION child{};
        CHECK(parent.spawn(argv[0],cmd.data(),nullptr,child));
        SendMessageW(a,WM_APP,trial%2?1:2,0);
        if(!graphics && trial<20 && rounds>=50) {
            // Cancel an extra launch before resume and verify no claim.
            CHECK(TerminateProcess(child.hProcess,42));
            CHECK(WaitForSingleObject(child.hProcess,3000)==WAIT_OBJECT_0);
            CHECK(parent.data->claimed==0);
            CloseHandle(child.hThread); CloseHandle(child.hProcess);
            child={};
            Launch retry;
            retry.create(config);
            cmd=L"worker --child "+std::to_wstring(reinterpret_cast<uintptr_t>(retry.handle));
            CHECK(retry.spawn(argv[0],cmd.data(),nullptr,child));
        }
        CHECK(ResumeThread(child.hThread)!=DWORD(-1));
        auto wait=WaitForSingleObject(child.hProcess,12000);
        if(wait!=WAIT_OBJECT_0) TerminateProcess(child.hProcess,1);
        DWORD code=0;
        GetExitCodeProcess(child.hProcess,&code);
        CloseHandle(child.hProcess); CloseHandle(child.hThread);
        if(code) std::printf("worker result 0x%08lX %.512s\n",code,parent.data->snapshot);
        CHECK(wait==WAIT_OBJECT_0 && code==0);
    }
    std::printf("%d handoffs in %llu ms\n",rounds,GetTickCount64()-timer);
    SendMessageW(a,WM_APP,1,0);
    WindowSourceConfig rule;
    rule.title_hint=L"fyxfixture-81a6";
    CHECK(!resolve_window(rule,error));
    rule.title_hint=cfg.title_hint;
    CHECK(resolve_window(rule,error)==b);
    rule.binding=bind_window(b);
    SendMessageW(b,WM_APP,1,0);
    CHECK(!resolve_window(rule,error));
    rule.binding.reset();
    rule.title_hint=L"FyxFixture-81A6-new";
    CHECK(!resolve_window(rule,error));
    rule.title_hint=L"   ";
    CHECK(!resolve_window(rule,error));
    rule.title_hint=L"FyxFixture-81A6";
    rule.process_name=L"NotThisFixture.exe";
    CHECK(!resolve_window(rule,error));
    for(int i=0;i<30;++i) {
        SendMessageW(a,WM_APP,i%3,0);
        CHECK(resolve_window(cfg,error)==a);
    }
    // Emulate exact numeric handle reuse by removing the lifetime property
    // without changing PID, creation time, thread, caption or class.
    auto replacement=bind_window(a);
    CHECK(replacement);
    auto invalidated=replacement->proof;
    replacement.reset();
    CHECK(!verify_window(invalidated));
    CHECK(resolve_window(cfg,error)==a);
    auto old=cfg.binding->proof;
    for(int i=0;i<100;++i) {
        auto invalid=old;
        switch(i%5) {
        case 0: invalid.hwnd=reinterpret_cast<uintptr_t>(b); break;
        case 1: invalid.pid+=i+1; break;
        case 2: invalid.created+=i+1; break;
        case 3: invalid.tid+=i+1; break;
        default: invalid.key[0]=L'X'; break;
        }
        CHECK(!verify_window(invalid));
    }
    SendMessageW(a,WM_APP+1,0,0);
    SendMessageW(b,WM_APP,0,0);
    CHECK(!resolve_window(cfg,error));
    CHECK(!verify_window(old));
    std::puts("PASS rename, decoy, rule loss, 30 caption changes, 100 rejected proof mutations, closure");
    return 0;
}
