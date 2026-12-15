#include "windows/text_input.h"
#include <vector>

static HWND focused(HWND w) {
    GUITHREADINFO info{sizeof info};
    return w && GetGUIThreadInfo(GetWindowThreadProcessId(w,nullptr),&info) ? info.hwndFocus : nullptr;
}
bool TextInput::capture() {
    target=testEdit?testEdit:GetForegroundWindow();
    focus=testEdit?testEdit:focused(target);
    return target && focus;
}
bool TextInput::sameTarget() const {
    if (testEdit) return target==testEdit && IsWindow(testEdit);
    return target && target==GetForegroundWindow() && focus==focused(target);
}
std::wstring wide(const std::string& utf8) {
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf8.c_str(),-1,nullptr,0);
    if (n<=1) return {};
    std::wstring s(n,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf8.c_str(),-1,s.data(),n);
    s.pop_back();
    return s;
}
bool TextInput::typeText(const std::string& utf8) const {
    auto s=wide(utf8);
    std::vector<INPUT> keys;
    for (wchar_t c:s) {
        // A Unicode line separator doesn't press Enter in chat applications.
        if (c==L'\n') c=L'\u2028';
        if (c<32) continue;
        INPUT key{};
        key.type=INPUT_KEYBOARD;
        key.ki.wScan=c;
        key.ki.dwFlags=KEYEVENTF_UNICODE;
        keys.push_back(key);
        key.ki.dwFlags|=KEYEVENTF_KEYUP;
        keys.push_back(key);
    }
    if (keys.empty() || !sameTarget()) return false;
    if (testEdit) {
        // Never synthesize global keyboard input during the isolated self-test.
        for (const auto& key:keys)
            if (!(key.ki.dwFlags & KEYEVENTF_KEYUP))
                SendMessageW(testEdit,WM_CHAR,key.ki.wScan,1);
        return true;
    }
    for (int vk:{VK_CONTROL,VK_MENU,VK_SHIFT,VK_LWIN,VK_RWIN})
        if (GetAsyncKeyState(vk)&0x8000) return false;
    return SendInput(static_cast<UINT>(keys.size()),keys.data(),sizeof(INPUT))==keys.size();
}
