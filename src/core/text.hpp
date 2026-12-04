#pragma once

#include <locale>
#include <string>

namespace text {
const std::locale& unicodeLocale();
std::wstring decode(const std::string& value);
std::string trim(const std::string& value);
std::wstring lower(const std::string& value);
}
