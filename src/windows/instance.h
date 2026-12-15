#pragma once
#include <windows.h>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <stdexcept>

namespace single_instance {
using Handle=std::unique_ptr<void,decltype(&CloseHandle)>;
inline constexpr wchar_t panelClass[]=L"TASR.Panel";
inline constexpr wchar_t panelTitle[]=L"T-ASR";

inline void closePrevious(HWND panel) {
    DWORD pid{};
    if (!GetWindowThreadProcessId(panel,&pid) || !pid || pid==GetCurrentProcessId()) return;
    Handle process(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_TERMINATE,
                               FALSE,pid),CloseHandle);
    if (!process) {
        if (GetLastError()==ERROR_INVALID_PARAMETER) return;
        throw std::runtime_error("Cannot access previous T-ASR. Check Windows privileges.");
    }
    // Validate the executable and keep its handle to avoid terminating a reused PID.
    wchar_t own[32768],other[32768];
    DWORD length=32768;
    DWORD n=GetModuleFileNameW(nullptr,own,32768);
    if (!n || n>=32768 || !QueryFullProcessImageNameW(process.get(),0,other,&length))
        throw std::runtime_error("Cannot verify previous T-ASR path");
    namespace fs=std::filesystem;
    auto name=fs::path(other).filename().wstring();
    if (!fs::equivalent(fs::path(own).parent_path(),fs::path(other).parent_path()) ||
        (_wcsicmp(name.c_str(),L"T-ASR.exe") && _wcsicmp(name.c_str(),L"T-ASR-ui.exe") &&
         _wcsicmp(name.c_str(),L"T-ASR-polish.exe")))
        throw std::runtime_error("A different T-ASR installation is running");
    DWORD owner{};
    if (!GetWindowThreadProcessId(panel,&owner) || owner!=pid) return;
    printf("T-ASR | 正在退出旧实例 (PID %lu)...\n",pid);
    PostMessageW(panel,WM_CLOSE,0,0);
    DWORD state=WaitForSingleObject(process.get(),4000);
    if (state==WAIT_TIMEOUT) {
        puts("T-ASR | 旧实例未及时退出，正在结束进程...");
        TerminateProcess(process.get(),0);
        state=WaitForSingleObject(process.get(),5000);
    }
    if (state!=WAIT_OBJECT_0) throw std::runtime_error("Previous T-ASR did not exit");
}

inline Handle acquire(bool replace) {
    // Serialize launches so the old lock cannot be held by competing waiters.
    Handle gate(CreateMutexW(nullptr,FALSE,L"Local\\T-ASR-Launch"),CloseHandle);
    if (!gate) throw std::runtime_error("Cannot create T-ASR launch mutex");
    auto wait=WaitForSingleObject(gate.get(),45000);
    if (wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED)
        throw std::runtime_error("Another T-ASR launch is still pending");
    struct Release { HANDLE gate; ~Release(){ReleaseMutex(gate);} } release{gate.get()};
    auto deadline=GetTickCount64()+30000;
    bool waiting=false;
    for (;;) {
        HANDLE raw=CreateMutexW(nullptr,FALSE,L"Local\\T-ASR-Demo");
        DWORD error=GetLastError();
        Handle lock(raw,CloseHandle);
        if (!lock) throw std::runtime_error("Cannot create T-ASR mutex");
        if (error!=ERROR_ALREADY_EXISTS) return lock;
        lock.reset();
        if (!replace) throw std::runtime_error("T-ASR already running; self-test skipped");
        if (GetTickCount64()>=deadline) throw std::runtime_error("Timed out waiting for the previous T-ASR");
        if (auto panel=FindWindowW(panelClass,panelTitle)) closePrevious(panel);
        else if (!waiting) {
            puts("T-ASR | 等待旧实例完成启动或退出...");
            waiting=true;
        }
        Sleep(80);
    }
}
}
