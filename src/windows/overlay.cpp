#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellscalingapi.h>
#include <cstdio>
#include "windows/overlay.h"

void overlay::render(HWND panel, Frame frame) {
    auto display=MonitorFromWindow(GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO monitor{sizeof monitor};
    if (!GetMonitorInfoW(display,&monitor)) return;
    auto r=monitor.rcWork;
    UINT dx=96,dy=96;
    GetDpiForMonitor(display,MDT_EFFECTIVE_DPI,&dx,&dy);
    float scale=std::min(dx/96.f,(r.right-r.left)/398.f);
    frame.scale=scale;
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
