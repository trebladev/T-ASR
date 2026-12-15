#pragma once
#include "hints.h"
#include <array>
#include "utf.h"
#include <regex>
#include <stdexcept>
#include <cstdio>
#include <filesystem>
#include <memory>

// One immutable set of rules for an entire utterance.
class RegexRules {
    struct Replacement { std::wregex pattern; std::wstring format; };
    std::vector<Replacement> replacements;
public:
    explicit RegexRules(const std::string& path) {
        if (path.empty()) return;
        std::ifstream file(path);
        if (!file) throw std::runtime_error("Cannot open "+path);
        size_t number=0;
        std::string line;
        while (std::getline(file,line)) {
            ++number;
            if (!line.empty() && line.back()=='\r') line.pop_back();
            if (line.compare(0,3,"\xef\xbb\xbf")==0) line.erase(0,3);
            if (line.empty() || line.front()=='#') continue;
            try {
                auto sep=line.find(" => ");
                if (!sep || sep==std::string::npos) throw std::runtime_error("Expected pattern => replacement");
                replacements.push_back({std::wregex(tasr::utf::widen(line.substr(0,sep))),tasr::utf::widen(line.substr(sep+4))});
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string(path)+":"+std::to_string(number)+" "+e.what());
            }
        }
        if (file.bad()) throw std::runtime_error("Cannot read regex file");
    }
    std::string replace(const std::string& text) const {
        if (replacements.empty()) return text;
        auto w=tasr::utf::widen(text);
        for (const auto& rule:replacements) {
            try { w=std::regex_replace(w,rule.pattern,rule.format); }
            catch (const std::regex_error& e) { fprintf(stderr,"Regex: %s\n",e.what()); }
        }
        try {
            return tasr::utf::narrow(w);
        } catch (const std::range_error&) { return text; }
    }
};

struct Vocabulary {
    std::shared_ptr<const Terms> terms;
    std::shared_ptr<const RegexRules> rules;
    std::shared_ptr<const HintIndex> hints;
    std::string prompt(const std::string& preview,std::string* topic=nullptr,std::string* hint=nullptr) const {
        auto result=terms->prompt(preview,topic);
        hints->append(preview,result,hint);
        return result;
    }
    std::string replace(const std::string& text) const { return rules->replace(text); }
};

class VocabularyStore {
    struct Stamp {
        std::string path;
        std::filesystem::file_time_type time{};
        std::uintmax_t bytes=0;
        bool operator==(const Stamp& b) const {
            return path==b.path && time==b.time && bytes==b.bytes;
        }
    };
    static Stamp inspect(const std::string& path) {
        if (path.empty()) return {};
        return {path,std::filesystem::last_write_time(path),std::filesystem::file_size(path)};
    }
    using Stamps=std::array<Stamp,4>;
    Stamps saved{};
    Vocabulary active;
public:
    const Vocabulary* operator->() const { return &active; }
    const Vocabulary& operator*() const { return active; }
    void reload(const std::string& base="config/terms.txt",const std::string& extra="config/infra.txt",
                const std::string& path="config/regex.txt",const std::string& hints="config/hints.tsv") {
        auto stamp=[&] {
            auto optional=[](const std::string& file) {
                return std::filesystem::exists(file)?inspect(file):Stamp{};
            };
            return Stamps{inspect(base),inspect(extra),optional(path),optional(hints)};
        };
        try {
            auto current=stamp();
            if (current==saved && active.terms) return;
            auto next=active;
            if (!next.terms || !(current[0]==saved[0] && current[1]==saved[1]))
                next.terms=std::make_shared<Terms>(base.c_str(),extra.c_str());
            if (!next.rules || !(current[2]==saved[2]))
                next.rules=std::make_shared<RegexRules>(current[2].path);
            if (!next.hints || !(current[3]==saved[3]))
                next.hints=std::make_shared<HintIndex>(current[3].path);
            if (current!=stamp()) throw std::runtime_error("Files changed during reload");
            active=std::move(next);
            saved=std::move(current);
        } catch (const std::exception& e) {
            fprintf(stderr,"Vocabulary: %s. Keeping previous rules.\n",e.what());
            if (!active.terms) active={std::make_shared<Terms>(base.c_str(),extra.c_str()),
                std::make_shared<RegexRules>(""),std::make_shared<HintIndex>("")};
        }
    }
};
