#pragma once
#include <objidl.h>
#include <gdiplus.h>
#include <string>
#include <algorithm>
#pragma comment(lib,"gdiplus.lib")

namespace overlay {
using namespace Gdiplus;
struct Runtime {
    ULONG_PTR token{};
    Runtime() {
        GdiplusStartupInput init;
        GdiplusStartup(&token,&init,nullptr);
    }
    ~Runtime(){ if(token) GdiplusShutdown(token); }
};
struct Frame {
    float scale;
    bool notice,working;
    std::wstring text;
    int seconds;
    const int* levels;
    std::wstring topic,hint;
    bool hasTags() const { return !notice && (!topic.empty() || !hint.empty()); }
    int width() const {return int((notice?332:398)*scale+.5f);}
    int height() const {return int((hasTags()?112:80)*scale+.5f);}
    void draw(Bitmap& bitmap) const {
        Graphics g(&bitmap);
        g.Clear(Color(0,0,0,0));
        g.SetPageUnit(UnitPixel);
        g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        auto round=[&](Color color,float x,float y,float w,float h,float r) {
            GraphicsPath p;
            float d=r*2;
            p.AddArc(x,y,d,d,180,90);
            p.AddArc(x+w-d,y,d,d,270,90);
            p.AddArc(x+w-d,y+h-d,d,d,0,90);
            p.AddArc(x,y+h-d,d,d,90,90);
            p.CloseFigure();
            SolidBrush b(color);
            g.FillPath(&b,&p);
        };
        if (hasTags()) g.TranslateTransform(0,32);
        const float w=notice?300.f:366.f,h=48.f,r=24.f;
        for(int i=13;i>0;--i) {
            float v=float(i);
            round(Color(BYTE(1+(13-i)/3),21,38,32),16-v,19-v,w+2*v,h+2*v,r+v);
        }
        round(Color(255,224,229,226),15.3f,15.3f,w+1.4f,h+1.4f,r+.7f);
        round(Color(255,255,255),16,16,w,h,r);
        Color ink(29,34,32),muted(102,110,107),green(6,184,94);
        auto write=[&](std::wstring s,float x,float y,float available,float size,Color color,bool center=false,bool tail=false) {
            Font font(L"Microsoft YaHei UI",size,FontStyleRegular,UnitPixel);
            SolidBrush brush(color);
            StringFormat fmt(StringFormat::GenericTypographic());
            fmt.SetFormatFlags(StringFormatFlagsNoWrap);
            fmt.SetLineAlignment(StringAlignmentCenter);
            if(center) fmt.SetAlignment(StringAlignmentCenter);
            if(tail) {
                auto fits=[&](const std::wstring& line) {
                    RectF bounds;
                    g.MeasureString(line.c_str(),-1,&font,PointF(0,0),&fmt,&bounds);
                    return bounds.Width<=available-2;
                };
                if(!fits(s)) {
                    size_t lo=0,hi=s.size();
                    while(lo<hi) {
                        size_t mid=(lo+hi)/2;
                        if(fits(L"…"+s.substr(mid))) hi=mid;
                        else lo=mid+1;
                    }
                    if(lo<s.size() && IS_LOW_SURROGATE(s[lo])) ++lo;
                    s=L"…"+s.substr(lo);
                }
            }
            g.DrawString(s.c_str(),-1,&font,RectF(x,y-18,available,36),&fmt,&brush);
        };
        if(notice) {
            write(text,26,40,w-20,14,ink,true);
            return;
        }
        // Use the last few audio blocks for the compact level indicator.
        for(int i=0;i<5;++i) {
            float bar=working?3.f:4.f+levels[19+i]*(1.2f-.25f*std::abs(i-2));
            round(green,34.f+i*5.f,40-bar/2,3,bar,1.5f);
        }
        write(text.empty()?(working?L"正在识别…":L"正在聆听…"):text,69,40,239,16,text.empty()?muted:ink,false,true);
        wchar_t time[16];
        swprintf_s(time,L"%02d:%02d",seconds/60,seconds%60);
        write(working?(text.empty()?L"":L"识别中"):time,318,40,50,13,muted,true);
        if (hasTags()) {
            Font font(L"Microsoft YaHei UI",13,FontStyleRegular,UnitPixel);
            StringFormat fmt(StringFormat::GenericTypographic());
            fmt.SetFormatFlags(StringFormatFlagsNoWrap);
            fmt.SetTrimming(StringTrimmingEllipsisCharacter);
            fmt.SetLineAlignment(StringAlignmentCenter);
            auto tag=[&](const std::wstring& value,const wchar_t* prefix,float x,float available,Color accent) {
                if (value.empty()) return x;
                RectF bounds;
                g.MeasureString(value.c_str(),-1,&font,PointF(),&fmt,&bounds);
                float width=std::min(available,52.f+bounds.Width);
                round(Color(205,21,32,39),x,-18,width,26,13);
                SolidBrush tint(accent),white(Color(255,255,255));
                g.DrawString(prefix,-1,&font,RectF(x+12,-18,22,26),&fmt,&tint);
                g.DrawString(value.c_str(),-1,&font,RectF(x+36,-18,width-46,26),&fmt,&white);
                return x+width+6;
            };
            float x=tag(topic,L"L2",26,hint.empty()?346.f:144.f,Color(116,246,185));
            tag(hint,L"L3",x,372-x,Color(144,205,255));
        }
    }
};
}

namespace overlay {
void render(HWND panel, Frame frame);
}
