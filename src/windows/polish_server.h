#pragma once
#include <windows.h>
#include <objbase.h>
#include <winsock2.h>
#include <iphlpapi.h>
#include <winrt/base.h>
#include <memory>
#include <string>
#include <vector>
#pragma comment(lib,"iphlpapi.lib")
#pragma comment(lib,"windowsapp.lib")

namespace polish {
// Run llama.cpp separately: audio.cpp ships incompatible DLLs with the same names.
class Server {
    using Handle=std::unique_ptr<void,decltype(&CloseHandle)>;
    Handle job{nullptr,CloseHandle}, process{nullptr,CloseHandle};
    DWORD pid{};
public:
    std::wstring key;
    unsigned short port{};

    bool start() {
        GUID id{};
        if (FAILED(CoCreateGuid(&id))) return false;
        key=winrt::to_hstring(winrt::guid(id));
        port=static_cast<unsigned short>(49152 + id.Data1 % 16384);
        std::wstring args=L"llama-server.exe --host 127.0.0.1 --port "+std::to_wstring(port)+
            L" --api-key "+key+L" -m models/Qwen3.5-2B/Qwen3.5-2B-Q8_0.gguf"
            L" -ngl 99 -c 2048 -np 1 --no-webui --log-disable";
        job.reset(CreateJobObjectW(nullptr,nullptr));
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!job || !SetInformationJobObject(job.get(),JobObjectExtendedLimitInformation,&info,sizeof info))
            return false;
        STARTUPINFOW si{sizeof si};
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(L"vendor\\llama\\llama-server.exe",args.data(),nullptr,nullptr,FALSE,
                            CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,nullptr,&si,&pi)) return false;
        process.reset(pi.hProcess);
        Handle thread(pi.hThread,CloseHandle);
        pid=pi.dwProcessId;
        if (!AssignProcessToJobObject(job.get(),process.get()) || ResumeThread(thread.get())==DWORD(-1)) {
            TerminateProcess(process.get(),1);
            return false;
        }
        return true;
    }
    bool alive() const { return process && WaitForSingleObject(process.get(),0)==WAIT_TIMEOUT; }
    bool listening() const {
        if (!alive()) return false;
        DWORD size=0;
        auto query=[&](void* data) {
            return GetExtendedTcpTable(data,&size,FALSE,AF_INET,TCP_TABLE_OWNER_PID_LISTENER,0);
        };
        if (query(nullptr)!=ERROR_INSUFFICIENT_BUFFER) return false;
        std::vector<unsigned char> data(size);
        if (query(data.data())!=NO_ERROR) return false;
        auto table=reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(data.data());
        for (DWORD i=0;i<table->dwNumEntries;++i) {
            const auto& row=table->table[i];
            if (row.dwOwningPid==pid && row.dwLocalAddr==0x0100007f &&
                row.dwLocalPort==_byteswap_ushort(port)) return true;
        }
        return false;
    }
};
}
