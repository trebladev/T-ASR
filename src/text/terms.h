#pragma once
#include "utf.h"
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <stdexcept>

// Match the original UTF-8 text once, without cascading substitutions.
class Terms {
    struct Node {
        std::map<char,size_t> next;
        std::string spelling;
        size_t order=0;
    };
    std::vector<Node> trie{1};
    size_t ruleCount=0;
    struct Topic { std::vector<std::string> cues, hints; };
    std::vector<Topic> topics;
public:
    static std::string folded(std::string s) {
        std::transform(s.begin(),s.end(),s.begin(),fold);
        return s;
    }
    static char fold(char c) { return c>='a' && c<='z' ? char(c-'a'+'A') : c; }
    static bool word(char c) {
        return (fold(c)>='A' && fold(c)<='Z') || (c>='0' && c<='9') || c=='_';
    }
private:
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
    }
    std::string prompt(const std::string& preview,std::string* topicName=nullptr) const {
        if (topicName) topicName->clear();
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
        if (selected && topicName && !selected->hints.empty()) *topicName=selected->cues.front();
        if (selected) for (const auto& hint:selected->hints) {
            if (!result.empty()) result+=", ";
            result+=hint;
        }
        return result;
    }
private:
    void insert(const std::string& alias,const std::string& spelling) {
        if (alias.size()>1024) throw std::runtime_error("Term alias exceeds 1024 bytes");
        size_t node=0;
        for (char c:alias) {
            auto edge=trie[node].next.emplace(fold(c),trie.size());
            node=edge.first->second;
            if (edge.second) trie.emplace_back();
        }
        if (trie[node].spelling.empty()) {
            trie[node].spelling=spelling;
            trie[node].order=ruleCount++;
        }
    }
    struct Match { size_t node=0, length=0, end=0; };
    // Follow literal spaces and optional inter-letter gaps independently.
    // Rank by alias bytes, not the number of spaces in the input.
    void match(const std::string& s,size_t pos,size_t node,size_t depth,Match& best) const {
        const auto& current=trie[node];
        if (!current.spelling.empty() && (pos==s.size() || !word(s[pos])) &&
            (depth>best.length || (depth==best.length && current.order<trie[best.node].order))) {
            char last=current.spelling.back();
            if (!(last>='0' && last<='9' && numberAfter(s,pos))) best={node,depth,pos};
        }
        if (pos==s.size() || current.next.empty()) return;
        auto follow=[&](size_t at) {
            auto it=current.next.find(fold(s[at]));
            if (it!=current.next.end()) match(s,at+1,it->second,depth+1,best);
        };
        follow(pos);
        if (!depth) return;
        size_t next=pos;
        while (next<s.size() && (s[next]==' ' || s[next]=='\t')) ++next;
        if (next>pos && next<s.size() && (word(s[pos-1]) || word(s[next]))) follow(next);
    }
    void load(const char* path,bool extra) {
        std::ifstream in(path);
        if (!in) throw std::runtime_error(std::string("Cannot open ")+path);
        std::string line;
        while (std::getline(in,line)) {
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (line.compare(0,3,"\xef\xbb\xbf")==0) line.erase(0,3);
            if (line.empty() || line[0]=='#') continue;
            tasr::utf::widen(line);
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
                if (!alias.empty()) insert(alias,spelling);
                if (end==std::string::npos) break;
                start=end+1;
            }
        }
        if (in.bad()) throw std::runtime_error(std::string("Cannot read ")+path);
    }
public:
    std::string normalize(const std::string& s) const {
        std::string out;
        for (size_t i=0;i<s.size();) {
            Match best;
            if (!(i && word(s[i-1]) && word(s[i]))) match(s,i,0,0,best);
            if (!best.length) out+=s[i++];
            else {
                out+=trie[best.node].spelling;
                i=best.end;
            }
        }
        return out;
    }
};
