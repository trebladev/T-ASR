#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include "app/desktop.h"
#include "app/dictation.h"
#include "app/history.h"
#include "app/polish.h"
#include "app/time.h"
#include "audio/microphone.h"
#include "windows/overlay.h"
#include "windows/instance.h"
#include "windows/text_input.h"

using tasr::Samples;

namespace {
struct DesktopRecognizer {
    tasr::Recognizer& model;
    bool live;
    polish::Cleaner cleaner;
    void begin() { model.begin(); }
    struct Result { std::string text,raw,normalized; tasr::VocabularyMatch match; };
    Result process(const Samples& audio, bool final) {
        Result result;
        result.text=model.process(audio,final,final?nullptr:&result.match);
        if (live && final) {
            result.raw=model.rawText();
            result.normalized=result.text;
            result.text=cleaner.run(result.text);
        }
        return result;
    }
};
constexpr UINT DOWN=WM_APP+1, UP=WM_APP+2, CANCEL=WM_APP+3, TRAY=WM_APP+4, SAVE_FAILED=WM_APP+5;
struct Desktop {
    // The low-level hook and window procedure run on the installing UI thread.
    static inline thread_local Desktop* active = nullptr;
    HWND panel{};
    HHOOK hook{};
    NOTIFYICONDATAW tray{};
    enum class State { Idle, Recording, Working, Notice };
    State state=State::Idle;
    DesktopRecognizer recognizer;
    DictationSession<DesktopRecognizer> session;
    Microphone mic;
    Samples demoAudio;
    history::Entry entry;
    std::future<void> writer;
    bool logging=true;
    void archive(const char* status);
    std::wstring preview,topic,hint;
    Clock::time_point pressed,released;
    TextInput input;
    bool held=false;
    std::wstring label;
    int levels[24]{};

    Desktop(tasr::Recognizer& model, Samples audio)
        : recognizer{model,audio.empty(),{}}, session(recognizer), demoAudio(std::move(audio)) { active = this; }
    ~Desktop() {
        if (writer.valid()) writer.wait();
        if (hook) UnhookWindowsHookEx(hook);
        if (tray.hWnd) Shell_NotifyIconW(NIM_DELETE, &tray);
        if (panel && IsWindow(panel)) DestroyWindow(panel);
        active = nullptr;
    }

    void show(State next, const wchar_t* message);
    void updatePreview();
    void cancel();
    void finish();
    void tick();
    void renderPanel();
    LRESULT onKey(int code, WPARAM event, LPARAM data);
    LRESULT onMessage(HWND w, UINT m, WPARAM wp, LPARAM lp);
    bool selfTest(HINSTANCE instance, tasr::Recognizer& model);
    int run(tasr::Recognizer& model, bool test);
};

LRESULT CALLBACK keyboard(int code, WPARAM event, LPARAM data) {
    return Desktop::active->onKey(code,event,data);
}
LRESULT CALLBACK windowProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    return Desktop::active->onMessage(w,m,wp,lp);
}

void Desktop::show(State next,const wchar_t* message) {
    if (next!=State::Recording && next!=State::Working) {
        preview.clear();
        topic.clear();
        hint.clear();
    }
    state=next;
    label=message;
    KillTimer(panel,1);
    if (state==State::Idle) { ShowWindow(panel,SW_HIDE); return; }
    renderPanel();
    ShowWindow(panel,SW_SHOWNOACTIVATE);
    SetTimer(panel,1,state==State::Notice ? 1400 : state==State::Working ? 10 : 30,nullptr);
}
void Desktop::updatePreview() {
    const auto& source=demoAudio.empty()?mic.captured():demoAudio;
    size_t end=demoAudio.empty()?source.size():std::min(source.size(),size_t(elapsed(pressed)*tasr::sampleRate/1000));
    auto text=session.update(source,end,!demoAudio.empty() && end==source.size());
    if (text) {
        preview=wide(text->text);
        topic=wide(text->match.topic);
        hint=wide(text->match.hint);
    }
}
void Desktop::cancel() {
    entry={};
    if (state==State::Recording) mic.stop();
    if (state==State::Working) { session.cancel(); ShowWindow(panel,SW_HIDE); }
    else show(State::Idle,L"");
}
void Desktop::archive(const char* status) {
    if (entry.audio.empty()) return;
    entry.status=status;
    try {
        writer=std::async(std::launch::async,[w=panel,record=std::move(entry)] {
            try { history::save(history::root(),record); }
            catch (const std::exception& e) {
                fprintf(stderr,"History: %s\n",e.what());
                PostMessageW(w,SAVE_FAILED,0,0);
            }
        });
    } catch (const std::exception& e) {
        fprintf(stderr,"History: %s\n",e.what());
        PostMessageW(panel,SAVE_FAILED,0,0);
    }
    entry={};
}
void Desktop::finish() {
    released=Clock::now();
    auto audio=demoAudio.empty()?mic.stop():demoAudio;
    if (!input.sameTarget()) return show(State::Idle,L"");
    if (recognizer.live && logging) entry.audio=audio;
    if (audio.size()<tasr::sampleRate/4) {
        archive("too_short");
        return show(State::Idle,L"");
    }
    double sum=0;
    for (float x:audio) sum+=x*x;
    if (sum/audio.size()<1e-7) {
        archive("silence");
        return show(State::Notice,L"未检测到声音");
    }
    show(State::Working,L"正在识别…");
    session.finish(std::move(audio));
}
void Desktop::tick() {
    if (state==State::Notice) return show(State::Idle,L"");
    if (state==State::Recording) {
        if (!input.sameTarget()) return cancel();
        if (elapsed(pressed)>120000) { mic.stop(); return show(State::Notice,L"超过两分钟，已取消"); }
        if (demoAudio.empty()) mic.read();
        updatePreview();
        std::move(levels+1,levels+24,levels);
        levels[23]=std::min(15,static_cast<int>(sqrt(mic.peak)*22));
        renderPanel();
    } else if (state==State::Working) {
        if (!input.sameTarget()) session.cancel();
        auto result=session.poll();
        if (!result) return;
        if (session.canceled()) { entry={}; return show(State::Idle,L""); }
        entry.latencyMs=static_cast<long long>(elapsed(released));
        entry.raw=std::move(result->raw);
        entry.normalized=std::move(result->normalized);
        entry.text=result->text;
        if (result->text.empty()) {
            archive("empty");
            return show(State::Notice,L"未识别到语音");
        }
        bool sent=input.typeText(result->text);
        archive(sent?"sent":"blocked");
        if (!sent) return show(State::Notice,L"输入受阻，请检查焦点");
        printf("Release to SendInput: %.1f ms\n",elapsed(released));
        show(State::Idle,L"");
    }
}

LRESULT Desktop::onKey(int code,WPARAM event,LPARAM data) {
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

void Desktop::renderPanel() {
    overlay::render(panel, {1.f, state==State::Notice, state==State::Working,
        state==State::Notice ? label : preview,
        state==State::Recording ? int(elapsed(pressed)/1000) : 0, levels,topic,hint});
}

LRESULT Desktop::onMessage(HWND w,UINT m,WPARAM wp,LPARAM lp) try {
    switch(m) {
    case DOWN:
        if (state==State::Idle || state==State::Notice) {
            if (!input.capture()) {show(State::Notice,L"请先选择输入框"); break;}
            pressed=Clock::now();
            entry={};
            GetLocalTime(&entry.started);
            session.start();
            preview.clear();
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
        break;
    case WM_PAINT: ValidateRect(w,nullptr); break;
    case SAVE_FAILED:
        if (state==State::Idle || state==State::Notice) show(State::Notice,L"听写记录保存失败");
        break;
    case TRAY:
        if (lp==WM_RBUTTONUP) {
            POINT pt{};
            GetCursorPos(&pt);
            HMENU menu=CreatePopupMenu();
            if (recognizer.live) {
                AppendMenuW(menu,MF_STRING|(logging?MF_CHECKED:0),2,L"保存语音和识别结果");
                AppendMenuW(menu,MF_STRING,3,L"打开听写记录");
            }
            AppendMenuW(menu,MF_STRING,1,L"退出 T-ASR");
            SetForegroundWindow(w);
            auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,w,nullptr);
            DestroyMenu(menu);
            if (choice==1) DestroyWindow(w);
            if (choice==2) {
                logging=!logging;
                if (!logging) entry={};
            }
            if (choice==3) {
                try {
                    auto dir=history::root();
                    std::filesystem::create_directories(dir);
                    if (INT_PTR(ShellExecuteW(w,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                        PostMessageW(w,SAVE_FAILED,0,0);
                } catch (const std::exception&) { PostMessageW(w,SAVE_FAILED,0,0); }
            }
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
    if (!session.canceled()) archive("error");
    fprintf(stderr,"%s\n",e.what());
    show(State::Notice,L"录音或识别失败");
    return 0;
}

// Exercise the same handlers with synthetic audio and our own edit control.
bool Desktop::selfTest(HINSTANCE instance, tasr::Recognizer& model) {
    WAVEFORMATEX format{WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
    auto query=waveInOpen(nullptr,WAVE_MAPPER,&format,0,0,WAVE_FORMAT_QUERY);
    printf("Mic format query: %u (0=ok)\n",query);
    HWND edit=CreateWindowW(L"EDIT",L"",WS_POPUP|WS_BORDER|ES_AUTOHSCROLL,
        80,80,640,40,nullptr,nullptr,instance,nullptr);
    if (!edit) return false;
    input.useTestEdit(edit);
    SendMessage(panel,DOWN,0,0);
    pressed-=std::chrono::milliseconds(2000);
    tick();
    session.wait();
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
    input.useTestEdit(nullptr);
    printf("Final text in isolated edit: %s (%zu chars)\n",ok?"PASS":"FAIL",wcslen(buf));
    // Exercise a natural pause and release with the actual model. No input
    // is injected, and the already finalized prefix must not be replayed.
    model.begin();
    auto sample=demoAudio;
    sample.resize(sample.size()+16000,0);
    auto prefix=model.process(sample,false);
    auto begin=Clock::now();
    auto reused=model.process(sample,true);
    printf("Release during silence (decode only): %.1f ms\n",elapsed(begin));
    sample.insert(sample.end(),demoAudio.begin(),demoAudio.end());
    auto both=model.process(sample,true);
    bool segmented=wide(prefix)==buf && prefix==reused && both==prefix+prefix;
    printf("Two segments with pause: %s\n",segmented?"PASS":"FAIL");
    return ok && live && segmented;
}

int Desktop::run(tasr::Recognizer& model,bool test) {
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    overlay::Runtime graphics;
    auto instance=GetModuleHandle(nullptr);
    WNDCLASSW wc{};
    wc.hInstance=instance;
    wc.lpfnWndProc=windowProc;
    wc.lpszClassName=single_instance::panelClass;
    if (!RegisterClassW(&wc)) throw std::runtime_error("Window registration failed");
    panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TRANSPARENT|WS_EX_LAYERED,
        wc.lpszClassName,test?L"T-ASR Test":single_instance::panelTitle,WS_POPUP,0,0,1,1,nullptr,nullptr,instance,nullptr);
    if (!panel) throw std::runtime_error("Overlay failed");
    tray.cbSize=sizeof tray;
    tray.hWnd=panel;
    tray.uID=1;
    tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
    tray.uCallbackMessage=TRAY;
    tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    wcscpy_s(tray.szTip,L"T-ASR • 按住右 Ctrl 说话，Esc 取消");
    if (test) {
        if (polish::enabled()) {
            logging=false;
            recognizer.live=true;
            recognizer.cleaner.warm();
            if (!recognizer.cleaner.waitReady()) return 1;
        }
        bool ok=selfTest(instance, model);
        DestroyWindow(panel);
        return ok?0:1;
    }
    if (recognizer.live) recognizer.cleaner.warm();
    hook=SetWindowsHookExW(WH_KEYBOARD_LL,keyboard,instance,0);
    if (!hook) throw std::runtime_error("Right Ctrl hook failed");
    if (!Shell_NotifyIconW(NIM_ADD,&tray)) throw std::runtime_error("Tray unavailable");
    puts("Hold Right Ctrl to speak. Esc cancels. Right-click tray icon to exit.");
    if (recognizer.live) puts("History ON: %LOCALAPPDATA%\\T-ASR\\history (toggle via tray)");
    if (!demoAudio.empty()) show(State::Notice,L"演示模式 · 使用固定样音");
    else if (!waveInGetNumDevs()) show(State::Notice,L"未检测到麦克风");

    MSG msg{};
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    mic.stop();
    return 0;
}
}

int desktop(tasr::Recognizer& model, bool test, Samples audio) {
    Desktop app(model, std::move(audio));
    return app.run(model, test);
}
