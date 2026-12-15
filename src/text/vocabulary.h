#pragma once
#include "terms.h"
#include <windows.h>
#include <regex>
#include <stdexcept>
#include <cstdio>
#include <filesystem>
#include <memory>

// One immutable set of rules for an entire utterance.
class Vocabulary {
    struct Replacement { std::wregex pattern; std::wstring format; };
    std::vector<Replacement> replacements;
    static std::wstring widen(const std::string& s) {
        if (s.empty()) return {};
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
        if (!n) throw std::runtime_error("Invalid UTF-8");
        std::wstring w(n,0);
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),w.data(),n);
        return w;
    }
public:
    Terms terms;
    explicit Vocabulary(const char* base="config/terms.txt",const char* extra="config/infra.txt",
                        const char* path="config/regex.txt"):terms(base,extra) {
        if (!path) return;
        std::ifstream file(path);
        if (!file && std::filesystem::exists(path)) throw std::runtime_error("Cannot open regex file");
        size_t number=0;
        std::string line;
        while (std::getline(file,line)) {
            ++number;
            if (line.compare(0,3,"\xef\xbb\xbf")==0) line.erase(0,3);
            if (line.empty() || line.front()=='#') continue;
            try {
                auto sep=line.find(" => ");
                if (!sep || sep==std::string::npos) throw std::runtime_error("Expected pattern => replacement");
                replacements.push_back({std::wregex(widen(line.substr(0,sep))),widen(line.substr(sep+4))});
            } catch (const std::exception& e) {
                throw std::runtime_error(std::string(path)+":"+std::to_string(number)+" "+e.what());
            }
        }
        if (file.bad()) throw std::runtime_error("Cannot read regex file");
    }
    std::string replace(const std::string& text) const {
        if (replacements.empty()) return text;
        auto w=widen(text);
        for (const auto& rule:replacements) {
            try { w=std::regex_replace(w,rule.pattern,rule.format); }
            catch (const std::regex_error& e) { fprintf(stderr,"Regex: %s\n",e.what()); }
        }
        if (w.empty()) return {};
        int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);
        if (!n) return text;
        std::string result(n,0);
        WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),result.data(),n,nullptr,nullptr);
        return result;
    }
};

class VocabularyStore {
    std::unique_ptr<const Vocabulary> active;
public:
    const Vocabulary* operator->() const { return active.get(); }
    void reload(const char* base="config/terms.txt",const char* extra="config/infra.txt",const char* path="config/regex.txt") {
        try {
            active=std::make_unique<Vocabulary>(base,extra,path);
        } catch (const std::exception& e) {
            fprintf(stderr,"Vocabulary: %s. Keeping previous rules.\n",e.what());
            if (!active) active=std::make_unique<Vocabulary>(base,extra,nullptr);
        }
    }
};
