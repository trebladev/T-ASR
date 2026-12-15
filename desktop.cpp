#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <future>
#include "mic.h"
#include "incremental.h"
#include "overlay.h"
#include <shellscalingapi.h>
#pragma comment(lib,"shcore.lib")

namespace {
constexpr UINT DOWN=WM_APP+1, UP=WM_APP+2, CANCEL=WM_APP+3, TRAY=WM_APP+4;
HWND panel{};
HHOOK hook{};
NOTIFYICONDATAW tray{};
enum class State { Idle, Recording, Working, Notice };
State state=State::Idle;
Engine* engine;
Microphone mic;
Samples demoAudio;
std::future<std::string> job;
std::future<std::string> partial;
std::wstring preview;
std::shared_ptr<Incremental> recording;
size_t lastFrame{};
bool stale{};
void renderPanel();
Clock::time_point pressed,released;
HWND target{}, focus{};
HWND testEdit{};
bool discarded=false, held=false;
std::wstring label;
int levels[24]{};

HWND focused(HWND w) {
    GUITHREADINFO info{sizeof info};
    return w && GetGUIThreadInfo(GetWindowThreadProcessId(w,nullptr),&info) ? info.hwndFocus : nullptr;
}
bool sameTarget() {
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
bool typeText(const std::string& utf8) {
    auto s=wide(utf8);
    std::vector<INPUT> keys;
    for (wchar_t c:s) {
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
void show(State next,const wchar_t* message) {
    if (next!=State::Recording && next!=State::Working) {
        preview.clear();
        recording.reset();
        stale=true;
        if (partial.valid()) SetTimer(panel,2,50,nullptr);
    }
    state=next;
    label=message;
    KillTimer(panel,1);
    if (state==State::Idle) { ShowWindow(panel,SW_HIDE); return; }
    renderPanel();
    ShowWindow(panel,SW_SHOWNOACTIVATE);
    SetTimer(panel,1,state==State::Notice ? 1400 : state==State::Working ? 10 : 30,nullptr);
}
std::string transcribe(Incremental& stream,const Samples& pcm,bool final) {
    auto result=stream.process(pcm,final,[](const Samples& audio,const std::string& hint) {
        return engine->decode(audio,hint);
    });
    return engine->vocabulary->replace(result);
}
// Never queue partials. A new snapshot is taken only when the GPU is free.
void updatePreview() {
    if (partial.valid()) {
        if (partial.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return;
        try {
            auto text=partial.get();
            if (!stale) preview=wide(text);
        } catch (const std::exception& e) { fprintf(stderr,"Preview: %s\n",e.what()); }
    }
    const auto& source=demoAudio.empty()?mic.captured():demoAudio;
    size_t end=demoAudio.empty()?source.size():std::min(source.size(),size_t(elapsed(pressed)*16));
    if (end-lastFrame<8000 && !(end==demoAudio.size() && end>lastFrame)) return;
    bool first=lastFrame==0;
    lastFrame=end;
    stale=false;
    partial=std::async(std::launch::async,[pcm=Samples(source.begin(),source.begin()+end),stream=recording,first] {
        if (first) engine->vocabulary.reload();
        return transcribe(*stream,pcm,false);
    });
}
void cancel() {
    if (state==State::Recording) mic.stop();
    if (state==State::Working) { discarded=true; ShowWindow(panel,SW_HIDE); }
    else show(State::Idle,L"");
}
void finish() {
    released=Clock::now();
    auto audio=demoAudio.empty()?mic.stop():demoAudio;
    if (audio.size()<4000 || !sameTarget()) return show(State::Idle,L"");
    double sum=0;
    for (float x:audio) sum+=x*x;
    if (sum/audio.size()<1e-7) return show(State::Notice,L"未检测到声音");
    discarded=false;
    show(State::Working,L"正在识别…");
    // Serialize use of the single audio.cpp session without blocking the UI.
    job=std::async(std::launch::async,[pcm=std::move(audio),prior=std::move(partial),stream=recording,first=lastFrame==0]() mutable {
        if (prior.valid()) prior.wait();
        if (first) engine->vocabulary.reload();
        return transcribe(*stream,pcm,true);
    });
}
void tick() {
    if (state==State::Notice) return show(State::Idle,L"");
    if (state==State::Recording) {
        if (!sameTarget()) return cancel();
        if (elapsed(pressed)>120000) { mic.stop(); return show(State::Notice,L"超过两分钟，已取消"); }
        if (demoAudio.empty()) mic.read();
        updatePreview();
        std::move(levels+1,levels+24,levels);
        levels[23]=std::min(15,static_cast<int>(sqrt(mic.peak)*22));
        renderPanel();
    } else if (state==State::Working) {
        if (!sameTarget()) discarded=true;
        if (job.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready) return;
        auto result=job.get();
        if (discarded) return show(State::Idle,L"");
        if (result.empty()) return show(State::Notice,L"未识别到语音");
        if (!typeText(result)) return show(State::Notice,L"输入受阻，请检查焦点");
        printf("Release to SendInput: %.1f ms\n",elapsed(released));
        show(State::Idle,L"");
    }
}

LRESULT CALLBACK keyboard(int code,WPARAM event,LPARAM data) {
    if (code==HC_ACTION) {
        auto& k=*reinterpret_cast<KBDLLHOOKSTRUCT*>(data);
        if (!(k.flags&LLKHF_INJECTED)) {
            bool down=!(k.flags&LLKHF_UP);
            if (k.vkCode==VK_RCONTROL) {
                if (down!=held) { held=down; PostMessage(panel,down?DOWN:UP,0,0); }
                return 1;
            }
            if (down && k.vkCode==VK_ESCAPE && (state==State::Recording||state==State::Working)) {
                PostMessage(panel,CANCEL,0,0);
                return 1;
            }
        }
    }
    return CallNextHookEx(hook,code,event,data);
}

void renderPanel() {
    auto display=MonitorFromWindow(GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO monitor{sizeof monitor};
    if (!GetMonitorInfoW(display,&monitor)) return;
    auto r=monitor.rcWork;
    UINT dx=96,dy=96;
    GetDpiForMonitor(display,MDT_EFFECTIVE_DPI,&dx,&dy);
    float scale=std::min(dx/96.f,(r.right-r.left)/398.f);
    overlay::Frame frame{scale,state==State::Notice,state==State::Working,
        state==State::Notice?label:preview,state==State::Recording?int(elapsed(pressed)/1000):0,levels};
    const int width=frame.width(),height=frame.height();
    BITMAPINFO info{};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;
    info.bmiHeader.biHeight=-height;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    void* bits=nullptr;
    HDC dc=CreateCompatibleDC(nullptr);
    if (!dc) return;
    auto dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if (dib) {
        {
            Gdiplus::Bitmap image(width,height,4*width,PixelFormat32bppPARGB,static_cast<BYTE*>(bits));
            frame.draw(image);
        }
        auto previous=SelectObject(dc,dib);
        POINT dst{(r.left+r.right-width)/2,r.bottom-height-LONG(14*scale)},src{};
        SIZE size{width,height};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(panel,nullptr,&dst,&size,dc,&src,0,&blend,ULW_ALPHA))
            fprintf(stderr,"Overlay update failed: %lu\n",GetLastError());
        SelectObject(dc,previous);
        DeleteObject(dib);
    }
    DeleteDC(dc);
}
LRESULT CALLBACK windowProc(HWND w,UINT m,WPARAM wp,LPARAM lp) try {
    switch(m) {
    case DOWN:
        if (state==State::Idle || state==State::Notice) {
            target=testEdit?testEdit:GetForegroundWindow();
            focus=testEdit?testEdit:focused(target);
            if (!target || !focus) {show(State::Notice,L"请先选择输入框"); break;}
            pressed=Clock::now();
            lastFrame=0;
            stale=true;
            preview.clear();
            recording=std::make_shared<Incremental>();
            KillTimer(panel,2);
            std::fill_n(levels,24,0);
            if (demoAudio.empty()) {
                if (!waveInGetNumDevs()) { show(State::Notice,L"未检测到麦克风"); break; }
                mic.start();
            }
            show(State::Recording,L"演示 · 松开识别样音");
        }
        break;
    case UP: if (state==State::Recording) finish(); break;
    case CANCEL: cancel(); break;
    case WM_TIMER:
        if (wp==1) tick();
        else if (wp==2 && stale && (!partial.valid() ||
                 partial.wait_for(std::chrono::milliseconds(0))==std::future_status::ready)) {
            partial={};
            KillTimer(panel,2);
        }
        break;
    case WM_PAINT: ValidateRect(w,nullptr); break;
    case TRAY:
        if (lp==WM_RBUTTONUP) {
            POINT pt{};
            GetCursorPos(&pt);
            HMENU menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,1,L"退出 T-ASR");
            SetForegroundWindow(w);
            auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,w,nullptr);
            DestroyMenu(menu);
            if (choice==1) DestroyWindow(w);
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default: return DefWindowProc(w,m,wp,lp);
    }
    return 0;
} catch(const std::exception& e) {
    mic.stop();
    fprintf(stderr,"%s\n",e.what());
    show(State::Notice,L"录音或识别失败");
    return 0;
}
}

// Exercise the same handlers with synthetic audio and our own edit control.
bool selfTest(HINSTANCE instance) {
    WAVEFORMATEX format{WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
    auto query=waveInOpen(nullptr,WAVE_MAPPER,&format,0,0,WAVE_FORMAT_QUERY);
    printf("Mic format query: %u (0=ok)\n",query);
    HWND edit=CreateWindowW(L"EDIT",L"",WS_POPUP|WS_BORDER|ES_AUTOHSCROLL,
        80,80,640,40,nullptr,nullptr,instance,nullptr);
    if (!edit) return false;
    testEdit=edit;
    SendMessage(panel,DOWN,0,0);
    pressed-=std::chrono::milliseconds(2000);
    tick();
    if (partial.valid()) partial.wait();
    tick();
    bool live=!preview.empty() && !GetWindowTextLengthW(edit);
    printf("Live preview before release: %s\n",live?"PASS":"FAIL");
    UpdateWindow(panel);
    pressed-=std::chrono::milliseconds(1600);
    tick();
    SendMessage(panel,UP,0,0);
    while (state==State::Working) { Sleep(10); tick(); }
    bool sent=state==State::Idle;
    wchar_t buf[80]{};
    for (int i=0;sent && i<100;++i) {
        MSG m{};
        while (PeekMessageW(&m,edit,0,0,PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (GetWindowTextW(edit,buf,80)>=29) break;
        Sleep(5);
    }
    bool ok=!wcscmp(buf,L"今天下午三点，我们在会议室讨论一下本地语音识别的测试结果。");
    DestroyWindow(edit);
    testEdit=nullptr;
    printf("Final text in isolated edit: %s (%zu chars)\n",ok?"PASS":"FAIL",wcslen(buf));
    // Exercise a natural pause and release with the actual model. No input
    // is injected, and the already finalized prefix must not be replayed.
    Incremental stream;
    auto sample=demoAudio;
    sample.resize(sample.size()+16000,0);
    auto prefix=transcribe(stream,sample,false);
    auto begin=Clock::now();
    auto reused=transcribe(stream,sample,true);
    printf("Release during silence (decode only): %.1f ms\n",elapsed(begin));
    sample.insert(sample.end(),demoAudio.begin(),demoAudio.end());
    auto both=transcribe(stream,sample,true);
    bool segmented=wide(prefix)==buf && prefix==reused && both==prefix+prefix;
    printf("Two segments with pause: %s\n",segmented?"PASS":"FAIL");
    return ok && live && segmented;
}

int desktop(Engine& model,bool test,Samples audio) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    overlay::Runtime graphics;
    demoAudio=std::move(audio);
    engine=&model;
    auto instance=GetModuleHandle(nullptr);
    WNDCLASSW wc{};
    wc.hInstance=instance;
    wc.lpfnWndProc=windowProc;
    wc.lpszClassName=L"TASR.Panel";
    if (!RegisterClassW(&wc)) throw std::runtime_error("Window registration failed");
    panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TRANSPARENT|WS_EX_LAYERED,
        wc.lpszClassName,L"T-ASR",WS_POPUP,0,0,1,1,nullptr,nullptr,instance,nullptr);
    if (!panel) throw std::runtime_error("Overlay failed");
    tray.cbSize=sizeof tray;
    tray.hWnd=panel;
    tray.uID=1;
    tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
    tray.uCallbackMessage=TRAY;
    tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    wcscpy_s(tray.szTip,L"T-ASR • 按住右 Ctrl 说话，Esc 取消");
    if (test) {
        bool ok=selfTest(instance);
        DestroyWindow(panel);
        return ok?0:1;
    }
    hook=SetWindowsHookExW(WH_KEYBOARD_LL,keyboard,instance,0);
    if (!hook) throw std::runtime_error("Right Ctrl hook failed");
    if (!Shell_NotifyIconW(NIM_ADD,&tray)) throw std::runtime_error("Tray unavailable");
    puts("Hold Right Ctrl to speak. Esc cancels. Right-click tray icon to exit.");
    if (!demoAudio.empty()) show(State::Notice,L"演示模式 · 使用固定样音");
    else if (!waveInGetNumDevs()) show(State::Notice,L"未检测到麦克风");

    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    UnhookWindowsHookEx(hook);
    Shell_NotifyIconW(NIM_DELETE,&tray);
    mic.stop();
    if (job.valid()) job.wait();
    if (partial.valid()) partial.wait();
    return 0;
}
