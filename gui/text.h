// Wording helpers for the panels.
#pragma once
#include <cctype>
#include <string>

// "GAS_LEAK" reads as "Gas leak".
inline std::string sentence(std::string code) {
    for (size_t i = 0; i < code.size(); i++)
        code[i] = code[i] == '_' ? ' ' : char(i ? std::tolower((unsigned char)code[i]) : std::toupper((unsigned char)code[i]));
    return code;
}
