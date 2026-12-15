#pragma once
#include <windows.h>
#include <string>

std::wstring wide(const std::string& utf8);

class TextInput {
    HWND target{}, focus{}, testEdit{};
public:
    void useTestEdit(HWND edit) { testEdit = edit; }
    bool capture();
    bool sameTarget() const;
    bool typeText(const std::string& utf8) const;
};
