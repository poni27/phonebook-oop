#include "text.hpp"

#include <algorithm>
#include <codecvt>
#include <stdexcept>

namespace {
std::wstring_convert<std::codecvt_utf8<wchar_t>> converter() {
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>{};
}
}

namespace text {
const std::locale& unicodeLocale() {
    static const std::locale selected = [] {
        for (const char* name : {"", "C.UTF-8", "en_US.UTF-8", "ru_RU.UTF-8", ".UTF-8"}) {
            try {
                std::locale candidate(name);
                if (std::isalpha(L'Я', candidate) && std::tolower(L'Ё', candidate) == L'ё')
                    return candidate;
            } catch (const std::runtime_error&) {
                // На разных ОС набор установленных локалей отличается.
            }
        }
        throw std::runtime_error("Для работы с именами нужна системная локаль UTF-8.");
    }();
    return selected;
}

std::wstring decode(const std::string& value) {
    auto utf8 = converter();
    try {
        auto result = utf8.from_bytes(value);
        if (utf8.converted() == value.size()) return result;
    } catch (const std::range_error&) {}
    throw std::invalid_argument("Строка должна быть в кодировке UTF-8.");
}

std::string trim(const std::string& value) {
    auto wide = decode(value);
    const auto space = [](wchar_t ch) { return std::isspace(ch, unicodeLocale()); };
    auto first = std::find_if_not(wide.begin(), wide.end(), space);
    auto last = std::find_if_not(wide.rbegin(), wide.rend(), space).base();
    if (first >= last) return {};
    return converter().to_bytes(std::wstring(first, last));
}

std::wstring lower(const std::string& value) {
    auto result = decode(value);
    for (auto& ch : result) ch = std::tolower(ch, unicodeLocale());
    return result;
}
}
