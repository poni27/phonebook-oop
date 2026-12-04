#include "text.hpp"

#include <algorithm>
#include <cwchar>
#include <stdexcept>

namespace {
using Encoding = std::codecvt<wchar_t, char, std::mbstate_t>;

bool readsUtf8(const std::locale& loc) {
    const std::string sample = u8"Ё";
    wchar_t result = 0;
    wchar_t* end = nullptr;
    const char* next = nullptr;
    std::mbstate_t state{};
    const auto& encoding = std::use_facet<Encoding>(loc);
    return encoding.in(state, sample.data(), sample.data() + sample.size(), next,
                       &result, &result + 1, end) == Encoding::ok
        && end == &result + 1 && result == L'Ё';
}
}

namespace text {
const std::locale& unicodeLocale() {
    static const std::locale selected = [] {
        for (const char* name : {"", "C.UTF-8", "en_US.UTF-8", "ru_RU.UTF-8", ".UTF-8"}) {
            try {
                std::locale candidate(name);
                if (readsUtf8(candidate) && std::isalpha(L'Я', candidate)
                    && std::tolower(L'Ё', candidate) == L'ё') return candidate;
            } catch (const std::runtime_error&) {
                // На разных ОС набор установленных локалей отличается.
            }
        }
        throw std::runtime_error("Для работы с именами нужна системная локаль UTF-8.");
    }();
    return selected;
}

std::wstring decode(const std::string& value) {
    if (value.empty()) return {};
    std::wstring result(value.size(), L'\0');
    std::mbstate_t state{};
    const char* next = nullptr;
    wchar_t* end = nullptr;
    const auto& encoding = std::use_facet<Encoding>(unicodeLocale());
    const auto status = encoding.in(state, value.data(), value.data()+value.size(), next,
                                    result.data(), result.data()+result.size(), end);
    if (status != Encoding::ok || next != value.data()+value.size())
        throw std::invalid_argument("Строка должна быть в кодировке UTF-8.");
    result.resize(static_cast<std::size_t>(end - result.data()));
    return result;
}

std::string trim(const std::string& value) {
    auto wide = decode(value);
    const auto space = [](wchar_t ch) { return std::isspace(ch, unicodeLocale()); };
    auto first = std::find_if_not(wide.begin(), wide.end(), space);
    auto last = std::find_if_not(wide.rbegin(), wide.rend(), space).base();
    if (first >= last) return {};
    if (first == wide.begin() && last == wide.end()) return value;

    // Результат является частью исходного UTF-8 и всегда помещается в этот буфер.
    std::string result(value.size(), '\0');
    std::mbstate_t state{};
    const wchar_t* next = nullptr;
    char* end = nullptr;
    const auto& encoding = std::use_facet<Encoding>(unicodeLocale());
    const auto status = encoding.out(state, wide.data() + (first - wide.begin()),
                                     wide.data() + (last - wide.begin()), next,
                                     result.data(), result.data() + result.size(), end);
    if (status != Encoding::ok) throw std::invalid_argument("Ошибка преобразования UTF-8.");
    result.resize(static_cast<std::size_t>(end - result.data()));
    return result;
}

std::wstring lower(const std::string& value) {
    auto result = decode(value);
    for (auto& ch : result) ch = std::tolower(ch, unicodeLocale());
    return result;
}
}
