#pragma once
#include "terms.h"
#include <string_view>

// Read-only cue -> prompt index. Entries never become normalization rules.
class HintIndex {
    struct Entry { std::string cue, hint; };
    std::vector<Entry> entries;
    std::vector<size_t> lengths;
    static constexpr size_t limit=8;
public:
    explicit HintIndex(const std::string& path) {
        if (path.empty()) return;
        std::ifstream file(path);
        if (!file) throw std::runtime_error("Cannot open "+path);
        std::string line;
        size_t number=0;
        while (std::getline(file,line)) {
            ++number;
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (line.compare(0,3,"\xef\xbb\xbf")==0) line.erase(0,3);
            if (line.empty() || line.front()=='#') continue;
            tasr::utf::widen(line);
            auto tab=line.find('\t');
            if (!tab || tab>96 || tab+1==line.size() || line.size()-tab-1>96 ||
                line.find('\t',tab+1)!=line.npos)
                throw std::runtime_error(path+":"+std::to_string(number)+" expected cue<TAB>hint");
            entries.push_back({Terms::folded(line.substr(0,tab)),line.substr(tab+1)});
            if (std::find(lengths.begin(),lengths.end(),tab)==lengths.end()) lengths.push_back(tab);
        }
        if (file.bad()) throw std::runtime_error("Cannot read "+path);
        std::sort(lengths.rbegin(),lengths.rend());
        std::stable_sort(entries.begin(),entries.end(),[](const Entry& a,const Entry& b){
            return a.cue<b.cue;
        });
    }

    void append(const std::string& preview,std::string& prompt,std::string* topHint=nullptr) const {
        if (topHint) topHint->clear();
        if (entries.empty() || preview.empty()) return;
        auto text=Terms::folded(preview);
        size_t count=0;
        // Most recent end position first, then longest cue, then file order.
        for (size_t end=text.size();end>0;--end) {
            if (end<text.size() && (text[end]&0xc0)==0x80) continue;
            if (end<text.size() && Terms::word(text[end-1]) && Terms::word(text[end])) continue;
            for (size_t n:lengths) {
                if (n>end) continue;
                size_t start=end-n;
                if ((text[start]&0xc0)==0x80) continue;
                if (start && Terms::word(text[start-1]) && Terms::word(text[start])) continue;
                std::string_view key(text.data()+start,n);
                auto it=std::lower_bound(entries.begin(),entries.end(),key,
                    [](const Entry& e,std::string_view k){return e.cue<k;});
                for (size_t i=0;i<limit && it!=entries.end() && it->cue==key;++i,++it) {
                    if ((", "+prompt+", ").find(", "+it->hint+", ")!=std::string::npos) continue;
                    if (!prompt.empty()) prompt+=", ";
                    prompt+=it->hint;
                    if (!count && topHint) *topHint=it->hint;
                    if (++count==limit) return;
                }
            }
        }
    }
};
