#pragma once
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

// Match the original UTF-8 text once, without cascading substitutions.
class Terms {
    struct Rule { std::string alias, spelling; };
    std::vector<Rule> rules;
    struct Topic { std::vector<std::string> cues, hints; };
    std::vector<Topic> topics;
    static std::string folded(std::string s) {
        std::transform(s.begin(),s.end(),s.begin(),fold);
        return s;
    }
    static char fold(char c) { return c>='a' && c<='z' ? char(c-'a'+'A') : c; }
    static bool word(char c) {
        return (fold(c)>='A' && fold(c)<='Z') || (c>='0' && c<='9') || c=='_';
    }
    static bool numberAfter(const std::string& s,size_t pos) {
        for (auto digit:{"零","一","二","三","四","五","六","七","八","九","十","幺","百","千"})
            if (s.compare(pos,3,digit)==0) return true;
        return false;
    }
public:
    std::string context;
    explicit Terms(const char* path="config/terms.txt",const char* extra="config/infra.txt") {
        load(path,false);
        load(extra,true);
        std::stable_sort(rules.begin(),rules.end(),[](const Rule& a,const Rule& b){
            return a.alias.size()>b.alias.size();
        });
    }
    std::string prompt(const std::string& preview) const {
        if (preview.empty()) return context;
        const auto text=folded(preview);
        const Topic* selected=nullptr;
        size_t best=0;
        for (const auto& topic:topics) {
            size_t score=0;
            for (const auto& cue:topic.cues) {
                auto pos=text.rfind(cue);
                if (pos==std::string::npos) continue;
                if (word(cue.front()) && pos && word(text[pos-1])) continue;
                size_t end=pos+cue.size();
                if (word(cue.back()) && end<text.size() && word(text[end])) continue;
                score+=text.size()+end;
            }
            if (score>best) { best=score; selected=&topic; }
        }
        std::string result=context;
        if (selected) for (const auto& hint:selected->hints) {
            if (!result.empty()) result+=", ";
            result+=hint;
        }
        return result;
    }
private:
    void load(const char* path,bool extra) {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in,line)) {
            if (line.compare(0,3,"\xef\xbb\xbf")==0) line.erase(0,3);
            if (line.empty() || line[0]=='#') continue;
            if (extra && line.front()=='[' && line.back()==']') {
                topics.emplace_back();
                for (size_t start=1;start<line.size()-1;) {
                    size_t end=line.find_first_of("|]",start);
                    if (end>start) topics.back().cues.push_back(folded(line.substr(start,end-start)));
                    start=end+1;
                }
                continue;
            }
            auto spelling=line.substr(0,line.find('|'));
            if (spelling.empty()) continue;
            if (!extra) {
                if (!context.empty()) context+=", ";
                context+=spelling;
            } else if (!topics.empty() && topics.back().hints.size()<8) {
                topics.back().hints.push_back(spelling);
            }
            size_t start=0;
            while (start<line.size()) {
                auto end=line.find('|',start);
                auto alias=line.substr(start,end-start);
                if (!alias.empty()) rules.push_back({alias,spelling});
                if (end==std::string::npos) break;
                start=end+1;
            }
        }
    }
public:
    std::string normalize(const std::string& s) const {
        std::string out;
        for (size_t i=0;i<s.size();) {
            size_t begin=i;
            for (const auto& rule:rules) {
                if (fold(s[i])!=fold(rule.alias.front())) continue;
                if (i && word(s[i-1]) && word(rule.alias.front())) continue;
                size_t j=i, k=0;
                for (;k<rule.alias.size();++k) {
                    if (k && rule.alias[k]!=' ' && (word(rule.alias[k-1]) || word(rule.alias[k])))
                        while (j<s.size() && (s[j]==' ' || s[j]=='\t')) ++j;
                    if (j>=s.size() || fold(s[j])!=fold(rule.alias[k])) break;
                    ++j;
                }
                if (k!=rule.alias.size()) continue;
                if (j<s.size() && word(s[j])) continue;
                if (rule.spelling.back()>='0' && rule.spelling.back()<='9' && numberAfter(s,j)) continue;
                out+=rule.spelling;
                i=j;
                break;
            }
            if (i==begin) out+=s[i++];
        }
        return out;
    }
};
