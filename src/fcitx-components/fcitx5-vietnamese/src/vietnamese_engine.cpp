/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "vietnamese_engine.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>
#include <string_view>
#include <unordered_set>

namespace vos::vietnamese {

namespace {

enum class VowelMod : unsigned char {
    None = 0,
    Circumflex, // â, ê, ô
    Breve,      // ă
    Horn,       // ơ, ư
};

constexpr std::array<std::string_view, 27> kAsciiOnsets = {
    "",   "b",  "c",  "ch", "d",  "g",  "gh", "gi", "h",
    "k",  "kh", "l",  "m",  "n",  "ng", "ngh", "nh", "p",
    "ph", "qu", "r",  "s",  "t",  "th", "tr", "v",  "x",
};

constexpr std::array<std::string_view, 9> kAsciiCodas = {
    "", "c", "ch", "m", "n", "ng", "nh", "p", "t",
};

bool isVowelAscii(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
}

bool isStopCoda(std::string_view coda) {
    return coda == "c" || coda == "ch" || coda == "p" || coda == "t";
}

struct VowelRow {
    char base;
    VowelMod mod;
    std::array<const char *, 6> forms; // none, sắc, huyền, hỏi, ngã, nặng
};

constexpr std::array<VowelRow, 12> kVowelRows = {{
    {'a', VowelMod::None, {"a", "á", "à", "ả", "ã", "ạ"}},
    {'a', VowelMod::Circumflex, {"â", "ấ", "ầ", "ẩ", "ẫ", "ậ"}},
    {'a', VowelMod::Breve, {"ă", "ắ", "ằ", "ẳ", "ẵ", "ặ"}},
    {'e', VowelMod::None, {"e", "é", "è", "ẻ", "ẽ", "ẹ"}},
    {'e', VowelMod::Circumflex, {"ê", "ế", "ề", "ể", "ễ", "ệ"}},
    {'i', VowelMod::None, {"i", "í", "ì", "ỉ", "ĩ", "ị"}},
    {'o', VowelMod::None, {"o", "ó", "ò", "ỏ", "õ", "ọ"}},
    {'o', VowelMod::Circumflex, {"ô", "ố", "ồ", "ổ", "ỗ", "ộ"}},
    {'o', VowelMod::Horn, {"ơ", "ớ", "ờ", "ở", "ỡ", "ợ"}},
    {'u', VowelMod::None, {"u", "ú", "ù", "ủ", "ũ", "ụ"}},
    {'u', VowelMod::Horn, {"ư", "ứ", "ừ", "ử", "ữ", "ự"}},
    {'y', VowelMod::None, {"y", "ý", "ỳ", "ỷ", "ỹ", "ỵ"}},
}};

const char *encodeVowel(char base, VowelMod mod, int tone) {
    for (const auto &row : kVowelRows) {
        if (row.base == base && row.mod == mod) {
            return row.forms[static_cast<size_t>(tone)];
        }
    }
    return "";
}

struct ParsedSyllable {
    std::string onset;
    std::string vowels;
    std::string coda;
    bool valid = false;
};

ParsedSyllable parseAsciiSyllable(std::string_view s) {
    ParsedSyllable out;
    if (s.empty() || s.size() > 7) {
        return out;
    }
    for (char c : s) {
        if (c < 'a' || c > 'z') {
            return out;
        }
    }

    size_t i = 0;
    while (i < s.size() && !isVowelAscii(s[i])) {
        ++i;
    }
    // Handle 'qu' + vowel and 'gi' + vowel.
    if (i == 1 && s.size() >= 3) {
        if ((s[0] == 'q' && s[1] == 'u' && isVowelAscii(s[2])) ||
            (s[0] == 'g' && s[1] == 'i' && isVowelAscii(s[2]))) {
            i = 2;
        }
    }

    std::string_view onset = s.substr(0, i);
    if (std::find(kAsciiOnsets.begin(), kAsciiOnsets.end(), onset) ==
        kAsciiOnsets.end()) {
        return out;
    }

    size_t vStart = i;
    while (i < s.size() && isVowelAscii(s[i])) {
        ++i;
    }
    std::string_view vowels = s.substr(vStart, i - vStart);
    if (vowels.empty() || vowels.size() > 3) {
        return out;
    }

    std::string_view coda = s.substr(i);
    if (std::find(kAsciiCodas.begin(), kAsciiCodas.end(), coda) ==
        kAsciiCodas.end()) {
        return out;
    }

    out.onset = std::string(onset);
    out.vowels = std::string(vowels);
    out.coda = std::string(coda);
    out.valid = true;
    return out;
}

std::vector<VowelMod> allowedModsForVowel(char base) {
    switch (base) {
    case 'a':
        return {VowelMod::None, VowelMod::Circumflex, VowelMod::Breve};
    case 'e':
        return {VowelMod::None, VowelMod::Circumflex};
    case 'o':
        return {VowelMod::None, VowelMod::Circumflex, VowelMod::Horn};
    case 'u':
        return {VowelMod::None, VowelMod::Horn};
    default:
        return {VowelMod::None};
    }
}

int pickTonePosition(const std::string &vowels,
                     const std::vector<VowelMod> &mods,
                     bool hasCoda,
                     bool modernTone) {
    if (vowels.size() == 1) {
        return 0;
    }
    int lastMod = -1;
    for (size_t i = 0; i < mods.size(); ++i) {
        if (mods[i] != VowelMod::None) {
            lastMod = static_cast<int>(i);
        }
    }
    if (lastMod >= 0) {
        return lastMod;
    }
    if (vowels.size() >= 3) {
        return 1;
    }
    if (hasCoda) {
        return 1;
    }
    if (modernTone &&
        ((vowels[0] == 'o' && (vowels[1] == 'a' || vowels[1] == 'e')) ||
         (vowels[0] == 'u' && vowels[1] == 'y'))) {
        return 1;
    }
    return 0;
}

// Lower-to-upper UTF-8 map for Vietnamese characters.
std::string toUpperUtf8Char(std::string_view ch) {
    if (ch.size() == 1 && ch[0] >= 'a' && ch[0] <= 'z') {
        return std::string(1, static_cast<char>(ch[0] - 'a' + 'A'));
    }
    static const std::unordered_map<std::string_view, const char *> kUpperMap = {
        {"đ", "Đ"}, {"á", "Á"}, {"à", "À"}, {"ả", "Ả"}, {"ã", "Ã"}, {"ạ", "Ạ"},
        {"â", "Â"}, {"ấ", "Ấ"}, {"ầ", "Ầ"}, {"ẩ", "Ẩ"}, {"ẫ", "Ẫ"}, {"ậ", "Ậ"},
        {"ă", "Ă"}, {"ắ", "Ắ"}, {"ằ", "Ằ"}, {"ẳ", "Ẳ"}, {"ẵ", "Ẵ"}, {"ặ", "Ặ"},
        {"é", "É"}, {"è", "È"}, {"ẻ", "Ẻ"}, {"ẽ", "Ẽ"}, {"ẹ", "Ẹ"}, {"ê", "Ê"},
        {"ế", "Ế"}, {"ề", "Ề"}, {"ể", "Ể"}, {"ễ", "Ễ"}, {"ệ", "Ệ"}, {"í", "Í"},
        {"ì", "Ì"}, {"ỉ", "Ỉ"}, {"ĩ", "Ĩ"}, {"ị", "Ị"}, {"ó", "Ó"}, {"ò", "Ò"},
        {"ỏ", "Ỏ"}, {"õ", "Õ"}, {"ọ", "Ọ"}, {"ô", "Ô"}, {"ố", "Ố"}, {"ồ", "Ồ"},
        {"ổ", "Ổ"}, {"ỗ", "Ỗ"}, {"ộ", "Ộ"}, {"ơ", "Ơ"}, {"ớ", "Ớ"}, {"ờ", "Ờ"},
        {"ở", "Ở"}, {"ỡ", "Ỡ"}, {"ợ", "Ợ"}, {"ú", "Ú"}, {"ù", "Ù"}, {"ủ", "Ủ"},
        {"ũ", "Ũ"}, {"ụ", "Ụ"}, {"ư", "Ư"}, {"ứ", "Ứ"}, {"ừ", "Ừ"}, {"ử", "Ử"},
        {"ữ", "Ữ"}, {"ự", "Ự"}, {"ý", "Ý"}, {"ỳ", "Ỳ"}, {"ỷ", "Ỷ"}, {"ỹ", "Ỹ"},
        {"ỵ", "Ỵ"},
    };
    auto it = kUpperMap.find(ch);
    if (it != kUpperMap.end()) {
        return it->second;
    }
    return std::string(ch);
}

size_t utf8CharLen(unsigned char lead) {
    if ((lead & 0x80) == 0) {
        return 1;
    }
    if ((lead & 0xE0) == 0xC0) {
        return 2;
    }
    if ((lead & 0xF0) == 0xE0) {
        return 3;
    }
    if ((lead & 0xF8) == 0xF0) {
        return 4;
    }
    return 1;
}

} // namespace

VietnamesePinyinEngine::VietnamesePinyinEngine(EngineOptions options)
    : options_(options) {}

bool VietnamesePinyinEngine::loadDictionary(const std::string &filePath) {
    std::ifstream in(filePath);
    if (!in.is_open()) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    loadDictionaryFromString(ss.str());
    return true;
}

void VietnamesePinyinEngine::loadDictionaryFromString(
    const std::string &content) {
    dict_.clear();
    sortedKeys_.clear();
    maxKeyLen_ = 0;

    std::istringstream in(content);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const auto tabPos = line.find('\t');
        if (tabPos == std::string::npos || tabPos == 0) {
            continue;
        }
        std::string key = toLowerAscii(line.substr(0, tabPos));
        std::string values = line.substr(tabPos + 1);
        auto &list = dict_[key];
        size_t start = 0;
        while (start <= values.size()) {
            size_t bar = values.find('|', start);
            std::string item = (bar == std::string::npos)
                                   ? values.substr(start)
                                   : values.substr(start, bar - start);
            if (!item.empty() &&
                std::find(list.begin(), list.end(), item) == list.end()) {
                list.push_back(std::move(item));
            }
            if (bar == std::string::npos) {
                break;
            }
            start = bar + 1;
        }
        if (key.size() > maxKeyLen_) {
            maxKeyLen_ = key.size();
        }
    }

    sortedKeys_.reserve(dict_.size());
    for (const auto &kv : dict_) {
        sortedKeys_.push_back(kv.first);
    }
    std::sort(sortedKeys_.begin(), sortedKeys_.end());
}

VietnamesePinyinEngine::CaseMode
VietnamesePinyinEngine::detectCase(const std::string &input) {
    if (input.empty()) {
        return CaseMode::Lower;
    }
    bool firstUpper = (input[0] >= 'A' && input[0] <= 'Z');
    bool allUpper = firstUpper && input.size() > 1;
    for (size_t i = 1; i < input.size(); ++i) {
        if (input[i] >= 'a' && input[i] <= 'z') {
            allUpper = false;
            break;
        }
    }
    if (allUpper) {
        return CaseMode::AllUpper;
    }
    return firstUpper ? CaseMode::Capitalized : CaseMode::Lower;
}

std::string VietnamesePinyinEngine::toLowerAscii(const std::string &input) {
    std::string out;
    out.reserve(input.size());
    for (char c : input) {
        if (c >= 'A' && c <= 'Z') {
            out.push_back(static_cast<char>(c - 'A' + 'a'));
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::string VietnamesePinyinEngine::applyCase(const std::string &utf8Text,
                                              CaseMode mode) {
    if (mode == CaseMode::Lower || utf8Text.empty()) {
        return utf8Text;
    }
    std::string out;
    out.reserve(utf8Text.size() + 4);
    size_t i = 0;
    bool first = true;
    while (i < utf8Text.size()) {
        const size_t len =
            std::min(utf8CharLen(static_cast<unsigned char>(utf8Text[i])),
                     utf8Text.size() - i);
        std::string_view ch(utf8Text.data() + i, len);
        if (mode == CaseMode::AllUpper || (mode == CaseMode::Capitalized && first)) {
            out += toUpperUtf8Char(ch);
            first = false;
        } else {
            out.append(ch.data(), ch.size());
        }
        i += len;
    }
    return out;
}

bool VietnamesePinyinEngine::isKnownOrValidSyllable(
    const std::string &lowerSyllable) const {
    if (dict_.find(lowerSyllable) != dict_.end()) {
        return true;
    }
    return parseAsciiSyllable(lowerSyllable).valid;
}

std::vector<std::string> VietnamesePinyinEngine::generateSyllableVariants(
    const std::string &lowerSyllable) const {
    const auto parsed = parseAsciiSyllable(lowerSyllable);
    if (!parsed.valid) {
        return {};
    }

    std::vector<std::string> onsets = {parsed.onset};
    if (parsed.onset == "d") {
        onsets.push_back("đ");
    }

    // Build valid vowel-modifier combinations.
    std::vector<std::vector<VowelMod>> modCombos = {{}};
    for (char v : parsed.vowels) {
        const auto allowed = allowedModsForVowel(v);
        std::vector<std::vector<VowelMod>> next;
        for (const auto &prefix : modCombos) {
            for (VowelMod m : allowed) {
                auto combo = prefix;
                combo.push_back(m);
                next.push_back(std::move(combo));
            }
        }
        modCombos = std::move(next);
    }

    // Filter out impossible multi-modifier combinations in Vietnamese
    // (keep all-none, single modifier, or 'ươ').
    std::vector<std::vector<VowelMod>> filteredCombos;
    for (const auto &combo : modCombos) {
        int modCount = 0;
        for (VowelMod m : combo) {
            if (m != VowelMod::None) {
                ++modCount;
            }
        }
        if (modCount <= 1) {
            filteredCombos.push_back(combo);
        } else if (modCount == 2 && parsed.vowels.size() >= 2) {
            bool isUo = false;
            for (size_t i = 0; i + 1 < parsed.vowels.size(); ++i) {
                if (parsed.vowels[i] == 'u' && parsed.vowels[i + 1] == 'o' &&
                    combo[i] == VowelMod::Horn &&
                    combo[i + 1] == VowelMod::Horn) {
                    isUo = true;
                    break;
                }
            }
            if (isUo) {
                filteredCombos.push_back(combo);
            }
        }
    }

    const bool stopCoda = isStopCoda(parsed.coda);
    const std::vector<int> tones =
        stopCoda ? std::vector<int>{1, 5} : std::vector<int>{0, 1, 2, 3, 4, 5};

    std::vector<std::string> results;
    for (const auto &onset : onsets) {
        for (const auto &combo : filteredCombos) {
            const int toneIdx = pickTonePosition(
                parsed.vowels, combo, !parsed.coda.empty(),
                options_.modernTonePlacement);
            for (int tone : tones) {
                std::string word = onset;
                for (size_t i = 0; i < parsed.vowels.size(); ++i) {
                    const int t =
                        (static_cast<int>(i) == toneIdx) ? tone : 0;
                    word += encodeVowel(parsed.vowels[i], combo[i], t);
                }
                word += parsed.coda;
                results.push_back(std::move(word));
            }
        }
    }
    return results;
}

std::vector<std::string>
VietnamesePinyinEngine::segment(const std::string &lowerInput) const {
    const size_t n = lowerInput.size();
    if (n == 0) {
        return {};
    }

    // DP to find segmentation maximizing dictionary phrase coverage and
    // minimizing piece count.
    constexpr int kNegInf = -1000000;
    std::vector<int> dp(n + 1, kNegInf);
    std::vector<size_t> prev(n + 1, 0);
    dp[0] = 0;

    const size_t maxPiece = std::max<size_t>(7, maxKeyLen_);
    for (size_t i = 0; i < n; ++i) {
        if (dp[i] == kNegInf) {
            continue;
        }
        const size_t limit = std::min(n, i + maxPiece);
        for (size_t j = i + 1; j <= limit; ++j) {
            std::string piece = lowerInput.substr(i, j - i);
            int score = kNegInf;
            auto it = dict_.find(piece);
            if (it != dict_.end()) {
                // Penalize extra splits so full syllables/phrases beat fragmented
                // 1-2 letter pieces, and reward multi-word dictionary phrases.
                const bool isPhrase = !it->second.empty() &&
                                      it->second[0].find(' ') != std::string::npos;
                score = static_cast<int>((j - i) * 10) - 12 +
                        (isPhrase ? 20 : 0);
            } else if (parseAsciiSyllable(piece).valid) {
                score = static_cast<int>((j - i) * 6) - 14;
            }
            if (score != kNegInf && dp[i] + score > dp[j]) {
                dp[j] = dp[i] + score;
                prev[j] = i;
            }
        }
    }

    if (dp[n] == kNegInf) {
        return {};
    }

    std::vector<std::string> pieces;
    for (size_t cur = n; cur > 0; cur = prev[cur]) {
        pieces.push_back(lowerInput.substr(prev[cur], cur - prev[cur]));
    }
    std::reverse(pieces.begin(), pieces.end());
    return pieces;
}

std::vector<Candidate>
VietnamesePinyinEngine::lookup(const std::string &input) const {
    std::vector<Candidate> results;
    if (input.empty()) {
        return results;
    }

    const CaseMode caseMode = detectCase(input);
    const std::string key = toLowerAscii(input);
    std::unordered_set<std::string> seen;

    auto pushCandidate = [&](const std::string &rawText, size_t consumed,
                             bool applyCaseTransform) {
        if (results.size() >= options_.maxCandidates || rawText.empty()) {
            return;
        }
        std::string text =
            applyCaseTransform ? applyCase(rawText, caseMode) : rawText;
        std::string dedupKey = text + "#" + std::to_string(consumed);
        if (seen.insert(dedupKey).second) {
            results.push_back(Candidate{std::move(text), consumed});
        }
    };

    // 1. Exact dictionary match for the full input.
    if (auto it = dict_.find(key); it != dict_.end()) {
        for (const auto &word : it->second) {
            pushCandidate(word, key.size(), true);
        }
    }

    // 2. Multi-syllable segmentation sentence candidate (like Chinese Pinyin),
    // skipped if key is already a single valid syllable in the dictionary.
    const bool isSingleSyllable = parseAsciiSyllable(key).valid;
    const auto segments = segment(key);
    if (!isSingleSyllable && segments.size() >= 2) {
        std::string joined;
        for (size_t i = 0; i < segments.size(); ++i) {
            if (i > 0) {
                joined.push_back(' ');
            }
            if (auto it = dict_.find(segments[i]);
                it != dict_.end() && !it->second.empty()) {
                joined += it->second[0];
            } else {
                auto variants = generateSyllableVariants(segments[i]);
                joined += variants.empty() ? segments[i] : variants[0];
            }
        }
        pushCandidate(joined, key.size(), true);
    }

    // 3. Algorithmic variants for single valid Vietnamese syllable.
    if (parseAsciiSyllable(key).valid) {
        const auto variants = generateSyllableVariants(key);
        for (const auto &v : variants) {
            pushCandidate(v, key.size(), true);
        }
    }

    // 4. Predictive prefix matches from dictionary (e.g. "vietn" -> "Việt Nam").
    if (key.size() >= 2 && !sortedKeys_.empty()) {
        auto it = std::lower_bound(sortedKeys_.begin(), sortedKeys_.end(), key);
        int prefixAdded = 0;
        while (it != sortedKeys_.end() &&
               it->compare(0, key.size(), key) == 0 && prefixAdded < 12) {
            if (*it != key) {
                const auto &words = dict_.at(*it);
                if (!words.empty()) {
                    pushCandidate(words[0], key.size(), true);
                    ++prefixAdded;
                }
            }
            ++it;
        }
    }

    // 5. Partial leading-prefix candidates for step-by-step selection (just like
    // Chinese Pinyin when selecting the first word of a multi-syllable buffer).
    if (key.size() >= 3) {
        const size_t maxPrefix = std::min(key.size() - 1, maxKeyLen_);
        for (size_t len = maxPrefix; len >= 1; --len) {
            std::string prefix = key.substr(0, len);
            if (auto it = dict_.find(prefix); it != dict_.end()) {
                size_t added = 0;
                for (const auto &word : it->second) {
                    pushCandidate(word, len, true);
                    if (++added >= 5) {
                        break;
                    }
                }
                if (segments.size() >= 2 && prefix == segments[0]) {
                    break;
                }
            }
        }
    }

    // 6. Always keep raw ASCII input as a fallback candidate at the end.
    pushCandidate(input, key.size(), false);
    return results;
}

} // namespace vos::vietnamese
