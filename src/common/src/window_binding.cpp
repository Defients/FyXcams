#include "fyxcam/common/window_binding.hpp"
#include <objbase.h>
namespace fyxcam {
namespace {
struct WindowSearchContext {
    const WindowSourceConfig& config;
    std::wstring title_filter;
    HWND exact = nullptr;
    HWND partial = nullptr;
    unsigned int exact_count = 0;
    unsigned int partial_count = 0;
};

bool contains(const std::wstring& title,const std::wstring& hint) {
    return !hint.empty() && FindStringOrdinal(FIND_FROMSTART,title.c_str(),-1,hint.c_str(),-1,TRUE)>=0;
}

bool is_capture_host_window(HWND hwnd) {
    DWORD process_id = 0;
    GetWindowThreadProcessId(hwnd, &process_id);
    if(process_id==GetCurrentProcessId()) return true;
    wchar_t name[96]{};
    GetClassNameW(hwnd,name,static_cast<int>(std::size(name)));
    return wcscmp(name,L"FyxCamControllerWindow")==0 || wcscmp(name,L"FyxCamSourcePickerWindow")==0 || wcscmp(name,L"Progman")==0 ||
        wcscmp(name,L"WorkerW")==0 || (GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOOLWINDOW);
}

std::wstring capture_window_title(HWND hwnd) {
    // Same-process title queries can synchronously call the controller's UI
    // thread while it is waiting for preview initialization.
    if (!IsWindowVisible(hwnd) || is_capture_host_window(hwnd)) return {};
    const int length = GetWindowTextLengthW(hwnd);
    if (length <= 0) return {};
    std::wstring title(static_cast<std::size_t>(length) + 1, L'\0');
    title.resize(GetWindowTextW(hwnd, title.data(), length + 1));
    return title;
}

bool matches_window_process(HWND hwnd, const std::wstring& expected) {
    if (expected.empty()) return true;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    wchar_t path[1024]{};
    DWORD length = static_cast<DWORD>(std::size(path));
    const bool read = QueryFullProcessImageNameW(process, 0, path, &length) != FALSE;
    CloseHandle(process);
    if (!read) return false;
    const auto basename = std::wstring_view(path, length);
    return CompareStringOrdinal(basename.substr(basename.find_last_of(L"\\/") + 1).data(), -1,
                                expected.c_str(), -1, TRUE) == CSTR_EQUAL;
}

BOOL CALLBACK window_enum_proc(HWND hwnd, LPARAM param) {
    auto& context = *reinterpret_cast<WindowSearchContext*>(param);
    const auto title = capture_window_title(hwnd);
    if (title.empty() || !contains(title,context.title_filter) ||
        !matches_window_process(hwnd, context.config.process_name)) return TRUE;

    if (title.size() == context.title_filter.size()) {
        context.exact = hwnd;
        ++context.exact_count;
    } else {
        context.partial = hwnd;
        ++context.partial_count;
    }
    return TRUE;
}


ULONGLONG process_birth(DWORD pid) {
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if (!process) return 0;
    FILETIME birth{},exit{},kernel{},user{};
    const bool ok=GetProcessTimes(process,&birth,&exit,&kernel,&user)!=FALSE;
    CloseHandle(process);
    return ok ? (ULONGLONG(birth.dwHighDateTime)<<32)|birth.dwLowDateTime : 0;
}
HANDLE marker() { return reinterpret_cast<HANDLE>(1); }
} // namespace

WindowBinding::~WindowBinding() {
    if (owner) RemovePropW(reinterpret_cast<HWND>(proof.hwnd),proof.key);
}

bool verify_window(const WindowProof& p) {
    HWND w=reinterpret_cast<HWND>(p.hwnd);
    DWORD pid{};
    return w && p.created && p.key[0] && !p.key[63] &&
        GetWindowThreadProcessId(w,&pid)==p.tid && pid==p.pid &&
        process_birth(pid)==p.created && GetPropW(w,p.key)==marker();
}

std::shared_ptr<WindowBinding> bind_window(HWND w) {
    if (!w || !IsWindowVisible(w) || GetAncestor(w,GA_ROOT)!=w || is_capture_host_window(w)) return {};
    auto lease=std::make_shared<WindowBinding>();
    auto& p=lease->proof;
    p.hwnd=reinterpret_cast<uintptr_t>(w);
    p.tid=GetWindowThreadProcessId(w,&p.pid);
    p.created=process_birth(p.pid);
    GUID id{};
    if (!p.created || FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,p.key,64) ||
        !SetPropW(w,p.key,marker())) return {};
    lease->owner=true;
    return verify_window(p) ? lease : nullptr;
}

bool window_matches(const WindowSourceConfig& config) {
    if (!config.binding) return false;
    const auto& p=config.binding->proof;
    HWND w=reinterpret_cast<HWND>(p.hwnd);
    if (!p.key[0] || p.key[63] || GetPropW(w,p.key)!=marker()) return false;
    if (config.follow) return true;
    return contains(capture_window_title(w),config.title_hint);
}

HWND resolve_window(const WindowSourceConfig& config, std::wstring& error) {
    if (config.binding || config.follow || config.hwnd) {
        if (config.binding && verify_window(config.binding->proof) &&
            (!config.hwnd || config.hwnd==config.binding->proof.hwnd) && window_matches(config)) {
            HWND w=reinterpret_cast<HWND>(config.binding->proof.hwnd);
            if (IsWindowVisible(w) && matches_window_process(w,config.process_name)) return w;
        }
        error=L"Window unavailable or changed. Choose it again in Browse.";
        return nullptr;
    }
    const auto& filter=config.title_hint;
    if (filter.find_first_not_of(L" \t\r\n")==std::wstring::npos) {
        error=L"Choose a window in Browse or enter a title.";
        return nullptr;
    }
    WindowSearchContext context{config,filter};
    if (!EnumWindows(window_enum_proc,reinterpret_cast<LPARAM>(&context))) {
        error=L"Window enumeration failed.";
        return nullptr;
    }
    if (context.exact_count==1) return context.exact;
    if (!context.exact_count && context.partial_count==1) return context.partial;
    error=context.exact_count || context.partial_count ?
        L"Multiple windows match. Choose one in Browse." : L"No visible window matches. Check the title or use Browse.";
    return nullptr;
}

void prepare_window(WindowSourceConfig& config) {
    std::wstring error;
    auto w=resolve_window(config,error);
    if (!w) throw ConfigError(error.find(L"Multiple")==0 ?
        "Multiple windows match. Choose one in Browse." :
        "Window unavailable or changed. Choose it again in Browse.");
    if (!config.binding) config.binding=bind_window(w);
    if (!config.binding || resolve_window(config,error)!=w)
        throw ConfigError("Cannot verify this window. Choose an accessible window in Browse.");
}
} // namespace fyxcam
