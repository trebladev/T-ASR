#pragma once
#include <stdexcept>
#include <string_view>
#include <string>
#include <cstdint>

// std::wregex must see the same UTF-16 code units on 16- and 32-bit wchar_t.
namespace tasr::utf {
inline std::wstring widen(std::string_view text) {
    std::wstring out;
    for (size_t i=0;i<text.size();) {
        unsigned char b=text[i++];
        if (b<128) { out+=wchar_t(b); continue; }
        if (b<0xc2 || b>0xf4) throw std::runtime_error("Invalid UTF-8");
        int count=b<0xe0 ? 1 : b<0xf0 ? 2 : 3;
        uint32_t cp=b & (0x3f >> count);
        for (int n=0;n<count;++n) {
            if (i==text.size() || (text[i]&0xc0)!=0x80) throw std::runtime_error("Invalid UTF-8");
            cp=(cp<<6) | (text[i++]&0x3f);
        }
        if ((count==2 && cp<0x800) || (count==3 && cp<0x10000) || cp>0x10ffff ||
            (cp>=0xd800 && cp<=0xdfff)) throw std::runtime_error("Invalid UTF-8");
        if (cp<0x10000) out+=wchar_t(cp);
        else {
            cp-=0x10000;
            out+=wchar_t(0xd800+(cp>>10));
            out+=wchar_t(0xdc00+(cp&1023));
        }
    }
    return out;
}

inline std::string narrow(std::wstring_view text) {
    std::string out;
    auto continuation=[&](uint32_t value){ out+=char(0x80|(value&63)); };
    for (size_t i=0;i<text.size();++i) {
        uint32_t cp=text[i];
        if (cp>=0xd800 && cp<=0xdfff) {
            if (cp>=0xdc00 || ++i==text.size() || text[i]<0xdc00 || text[i]>0xdfff)
                throw std::range_error("Unpaired UTF-16 surrogate");
            cp=0x10000+((cp-0xd800)<<10)+(text[i]-0xdc00);
        }
        if (cp<128) { out+=char(cp); continue; }
        if (cp<0x800) out+=char(0xc0|(cp>>6));
        else {
            if (cp<0x10000) out+=char(0xe0|(cp>>12));
            else {
                out+=char(0xf0|(cp>>18));
                continuation(cp>>12);
            }
            continuation(cp>>6);
        }
        continuation(cp);
    }
    return out;
}
}
