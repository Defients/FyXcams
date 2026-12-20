#pragma once
#include "fyxcam/common/config.hpp"
#include <windows.h>
namespace fyxcam {
// SetProp associates a unique marker with the window object, not its
// recyclable numeric handle. Never persist it or use a title as a substitute.
struct WindowProof {
    uintptr_t hwnd{};
    DWORD pid{}, tid{};
    ULONGLONG created{};
    wchar_t key[64]{};
};
struct WindowBinding {
    WindowProof proof{};
    bool owner = false;
    ~WindowBinding();
};
std::shared_ptr<WindowBinding> bind_window(HWND hwnd);
bool verify_window(const WindowProof& proof);
bool window_matches(const WindowSourceConfig& config);
HWND resolve_window(const WindowSourceConfig& config, std::wstring& error);
void prepare_window(WindowSourceConfig& config);
} // namespace fyxcam
