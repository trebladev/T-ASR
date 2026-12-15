#pragma once
#include <string>
#include <string_view>

namespace dictation {
// Chinese digit characters below each occupy three UTF-8 bytes.
inline char digit(std::string_view s) {
    if (s.empty()) return 0;
    if (s.front()>='0' && s.front()<='9') return s.front();
    if (s.size()<3 || static_cast<unsigned char>(s.front())<0xe0) return 0;
    constexpr std::string_view forms="零一二三四五六七八九〇幺";
    auto pos=forms.find(s.substr(0,3));
    return pos==forms.npos ? 0 : "012345678901"[pos/3];
}

inline bool afterLabel(std::string_view before) {
    auto trim=[&] {
        auto end=before.find_last_not_of(" \t:");
        before=before.substr(0,end+1);
    };
    auto ends=[&](std::string_view word) {
        return before.size()>=word.size() && before.substr(before.size()-word.size())==word;
    };
    trim();
    if (ends("是") || ends("为") || ends("：")) before.remove_suffix(3);
    trim();
    return ends("验证码") || ends("密码") || ends("编号") || ends("号码") ||
           ends("尾号") || ends("房间号") || ends("工号") || ends("端口") || ends("输入");
}

inline int place(std::string_view c) {
    if (c=="十") return 10;
    if (c=="百") return 100;
    if (c=="千") return 1000;
    if (c=="万") return 10000;
    return 0;
}

inline bool measured(std::string_view suffix) {
    if (suffix.substr(0,6)=="元旦" || suffix.substr(0,6)=="元素" ||
        suffix.substr(0,9)=="元一次" || suffix.substr(0,9)=="元二次" ||
        suffix.substr(0,6)=="元化") return false;
    for (std::string_view unit:{"块钱","元","美元","欧元","公斤","千克","公里","千米","厘米","毫米","毫升"})
        if (suffix.substr(0,unit.size())==unit) return true;
    return false;
}

// Parse a whole cardinal. Never guess the missing place in 一百二 or 三四百.
inline int cardinal(std::string_view s) {
    int total=0, group=0, last=10000, pending=-1;
    bool zero=false;
    for (;!s.empty();s.remove_prefix(3)) {
        auto c=s.substr(0,3);
        int scale=place(c);
        if (!scale) {
            if (pending>=0) return -1;
            int n=c=="两" ? 2 : digit(c)-'0';
            if (!n) {
                if (zero || (!group && !total)) return -1;
                zero=true;
            } else pending=n;
        } else if (scale==10000) {
            if (total || (pending<0 && (!group || zero))) return -1;
            if (pending>=0 && group && last>10 && !zero) return -1;
            total=(group+(pending<0 ? 0 : pending))*10000;
            group=0;
            last=10000;
            pending=-1;
            zero=false;
        } else {
            if (scale>=last) return -1;
            if (pending<0 && scale==10 && !group) pending=1;
            if (pending<0) return -1;
            group+=pending*scale;
            last=scale;
            pending=-1;
            zero=false;
        }
    }
    if (pending<0) return zero ? -1 : total+group;
    if ((group || total) && last>10 && !zero) return -1;
    return total+group+pending;
}

inline std::string formatDigits(std::string_view text) {
    std::string out;
    size_t scanned=0;
    for (size_t i=0;i<text.size();) {
        // Inspect each Chinese number only once, including ambiguous ranges.
        if (i>=scanned && static_cast<unsigned char>(text[i])>=0xe0) {
            scanned=i;
            while (scanned+3<=text.size()) {
                auto c=text.substr(scanned,3);
                if (c=="千" && measured(text.substr(scanned))) break;
                if (static_cast<unsigned char>(c.front())<0xe0 ||
                    !(place(c) || c=="两" || digit(c))) break;
                scanned+=3;
            }
            bool fraction=i>=3 && text.substr(i-3,3)=="点";
            bool mixed=i && text[i-1]>='0' && text[i-1]<='9';
            if (scanned>i && !fraction && !mixed && measured(text.substr(scanned))) {
                auto number=text.substr(i,scanned-i);
                int value=cardinal(number);
                if (value>=0) {
                    out+=std::to_string(value);
                    i=scanned;
                    continue;
                }
            }
        }
        if (!digit(text.substr(i))) {
            out+=text[i++];
            continue;
        }
        const size_t start=i;
        std::string digits;
        bool chinese=false;
        while (auto d=digit(text.substr(i))) {
            digits+=d;
            bool ascii=text[i]==d;
            chinese|=!ascii;
            i+=ascii ? 1 : 3;
            auto next=text.find_first_not_of(" \t",i);
            if (next==text.npos || !digit(text.substr(next))) break;
            // A space after a technical name like FP16 ends its numeric part.
            if (next!=i && ascii && !chinese) break;
            i=next;
        }
        // Keep short ambiguous phrases such as 一二次 and 三四天.
        auto before=text.substr(0,start);
        auto after=text.substr(i);
        bool sequence=digits.size()>=3 || (digits.size()==2 && afterLabel(before));
        if (start && ((text[start-1]>='A' && text[start-1]<='Z') ||
                      (text[start-1]>='a' && text[start-1]<='z')) &&
            text[start]>='0' && text[start]<='9') sequence=false;
        if (chinese && sequence && after.substr(0,6)!="等奖" &&
            after.substr(0,6)!="年级" && after.substr(0,3)!="十" &&
            after.substr(0,3)!="百" && after.substr(0,3)!="千")
            out+=digits;
        else
            out+=text.substr(start,i-start);
    }
    return out;
}
}
