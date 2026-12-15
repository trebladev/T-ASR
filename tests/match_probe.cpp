#include "text/vocabulary.h"
#include <iostream>

// One UTF-8 preview per line. Fail closed on missing or malformed dictionaries.
int main() try {
    Vocabulary v{std::make_shared<Terms>(), std::make_shared<RegexRules>(""),
                 std::make_shared<HintIndex>("config/hints.tsv")};
    std::string preview;
    while (std::getline(std::cin,preview)) {
        if (!preview.empty() && preview.back()=='\r') preview.pop_back();
        std::string topic,top;
        const auto full=v.prompt(preview,&topic,&top);
        const auto base=v.terms->prompt(preview);
        if (full.compare(0,base.size(),base)!=0)
            throw std::runtime_error("Inconsistent prompt prefix");
        auto hints=full.substr(base.size());
        if (!base.empty() && !hints.empty()) hints.erase(0,2);
        if (hints.substr(0,hints.find(", "))!=top)
            throw std::runtime_error("Ambiguous L3 delimiter");
        std::cout<<topic<<'\t'<<hints<<'\n';
    }
    return std::cin.bad() || !std::cout;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
