#pragma once
#include "fyxcam/common/window_binding.hpp"
#include <cstring>

namespace fyxcam {
// Anonymous section, explicitly inherited only by the suspended producer.
// Never added to the Frame Server transport. One section per launch.
enum class LaunchStage : LONG { snapshot, target, probe, transport, capture, registration, running };
struct LaunchData {
    DWORD child{};
    volatile LONG claimed{};
    volatile LONG stage{};
    HRESULT failure{};
    WindowProof proof{};
    double estimate{}, budget{};
    bool adjusted{};
    char snapshot[65536]{};
    void mark(LaunchStage s) { InterlockedExchange(&stage,static_cast<LONG>(s)); }
    LaunchStage current() { return static_cast<LaunchStage>(InterlockedCompareExchange(&stage,0,0)); }
};
class Launch {
public:
    HANDLE handle{};
    LaunchData* data{};
    std::shared_ptr<WindowBinding> binding;
    Launch()=default;
    Launch(const Launch&)=delete;
    Launch& operator=(const Launch&)=delete;
    ~Launch(){
        if(data) UnmapViewOfFile(data);
        if(handle) CloseHandle(handle);
    }
    void map(HANDLE h) {
        handle=h;
        if (!h || !(data=static_cast<LaunchData*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(LaunchData)))))
            throw ConfigError("Cannot open the controller launch snapshot.");
    }
    void create(const InstanceConfig& config) {
        auto json=config_to_json(config);
        if(json.size()>=sizeof(LaunchData::snapshot)) throw ConfigError("Configuration is too large for launch.");
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        map(CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(LaunchData),nullptr));
        memcpy(data->snapshot,json.c_str(),json.size()+1);
        binding=config.source.window.binding;
        if(binding) data->proof=binding->proof;
    }
    void accept(InstanceConfig& config) {
        if(data->child!=GetCurrentProcessId() || InterlockedCompareExchange(&data->claimed,1,0)!=0 ||
           data->snapshot[sizeof(data->snapshot)-1] || config_to_json(config)!=data->snapshot)
            throw ConfigError("Launch expired or camera settings changed. Reload and retry.");
        data->mark(LaunchStage::target);
        if(config.source.type==CaptureSourceType::window) {
            binding=std::make_shared<WindowBinding>();
            binding->proof=data->proof;
            config.source.window.binding=binding;
            prepare_window(config.source.window);
        }
    }
    bool spawn(const wchar_t* exe,wchar_t* command,const wchar_t* folder,PROCESS_INFORMATION& process) {
        STARTUPINFOEXW si{};
        si.StartupInfo.cb=sizeof(si);
        SIZE_T size{};
        InitializeProcThreadAttributeList(nullptr,1,0,&size);
        auto storage=std::make_unique<unsigned char[]>(size);
        si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.get());
        if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)) return false;
        bool ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                        &handle,sizeof(handle),nullptr,nullptr) &&
            CreateProcessW(exe,command,nullptr,nullptr,TRUE,
                CREATE_NO_WINDOW|CREATE_SUSPENDED|EXTENDED_STARTUPINFO_PRESENT,
                nullptr,folder,&si.StartupInfo,&process);
        DWORD error=GetLastError();
        DeleteProcThreadAttributeList(si.lpAttributeList);
        SetHandleInformation(handle,HANDLE_FLAG_INHERIT,0);
        if(ok) data->child=process.dwProcessId;
        else SetLastError(error);
        return ok;
    }
};
} // namespace fyxcam
