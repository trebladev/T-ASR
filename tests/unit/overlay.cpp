#define NOMINMAX
#include <windows.h>
#include "windows/overlay.h"
#include "text/vocabulary.h"
#pragma comment(lib,"ole32.lib")
int main(){
    overlay::Runtime runtime;
    CLSID png;
    CLSIDFromString(L"{557cf406-1a04-11d3-9a73-0000f81ef32e}",&png);
    int levels[]={0,1,2,4,5,3,2,1,0,1,3,6,11,12,7,6,7,4,2,2,3,4,2,1};
    for(int i=0;i<5;i++){
        overlay::Frame f{i==0?1.f:i==1?2.f:1.5f,i==3,i==4,
            i==0?L"今天下午三点，我们在会议室讨论一下本地语音识别的测试结果。":
            i==2?L"":i==3?L"按住右 Ctrl 说话":L"明天下午三点，我们在会议室见。",12,levels};
        if (i==1) {
            VocabularyStore store;
            store.reload();
            std::string topic,hint;
            const std::string text="推理时如何管理虚拟内存";
            store->prompt(text,&topic,&hint);
            f.text=tasr::utf::widen(text);
            f.topic=tasr::utf::widen(topic);
            f.hint=tasr::utf::widen(hint);
        }
        if (i==4) f.hint=L"extremely long technical phrase for testing ellipsis";
        Gdiplus::Bitmap img(f.width(),f.height(),PixelFormat32bppPARGB);
        f.draw(img);
        if(img.Save((L"out/panel"+std::to_wstring(i)+L".png").c_str(),&png)!=Gdiplus::Ok) return 1;
    }
}
