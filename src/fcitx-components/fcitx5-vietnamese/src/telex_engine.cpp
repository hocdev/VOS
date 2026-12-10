/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "telex_engine.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace vos::vietnamese {

namespace {

constexpr std::array<std::string_view, 28> kValidOnsets = {
    "",   "b",  "c",  "ch", "d",  "đ",  "g",  "gh", "gi", "h",
    "k",  "kh", "l",  "m",  "n",  "ng", "ngh", "nh", "p",  "ph",
    "qu", "r",  "s",  "t",  "th", "tr", "v",  "x",
};

constexpr std::array<std::string_view, 9> kValidCodas = {
    "", "c", "ch", "m", "n", "ng", "nh", "p", "t",
};

bool isAsciiAlpha(char ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

bool isAsciiDigit(char ch) { return ch >= '0' && ch <= '9'; }

char toLowerAscii(char ch) {
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<char>(ch - 'A' + 'a');
    }
    return ch;
}

bool isUpperAscii(char ch) { return ch >= 'A' && ch <= 'Z'; }

struct TelexVowelRow {
    char base;
    unsigned char mod;
    std::array<const char *, 6> lower;
    std::array<const char *, 6> upper;
};

constexpr std::array<TelexVowelRow, 12> kTelexVowelTable = {{
    {'a', 0, {"a", "á", "à", "ả", "ã", "ạ"}, {"A", "Á", "À", "Ả", "Ã", "Ạ"}},
    {'a', 1, {"â", "ấ", "ầ", "ẩ", "ẫ", "ậ"}, {"Â", "Ấ", "Ầ", "Ẩ", "Ẫ", "Ậ"}},
    {'a', 2, {"ă", "ắ", "ằ", "ẳ", "ẵ", "ặ"}, {"Ă", "Ắ", "Ằ", "Ẳ", "Ẵ", "Ặ"}},
    {'e', 0, {"e", "é", "è", "ẻ", "ẽ", "ẹ"}, {"E", "É", "È", "Ẻ", "Ẽ", "Ẹ"}},
    {'e', 1, {"ê", "ế", "ề", "ể", "ễ", "ệ"}, {"Ê", "Ế", "Ề", "Ể", "Ễ", "Ệ"}},
    {'i', 0, {"i", "í", "ì", "ỉ", "ĩ", "ị"}, {"I", "Í", "Ì", "Ỉ", "Ĩ", "Ị"}},
    {'o', 0, {"o", "ó", "ò", "ỏ", "õ", "ọ"}, {"O", "Ó", "Ò", "Ỏ", "Õ", "Ọ"}},
    {'o', 1, {"ô", "ố", "ồ", "ổ", "ỗ", "ộ"}, {"Ô", "Ố", "Ồ", "Ổ", "Ỗ", "Ộ"}},
    {'o', 3, {"ơ", "ớ", "ờ", "ở", "ỡ", "ợ"}, {"Ơ", "Ớ", "Ờ", "Ở", "Ỡ", "Ợ"}},
    {'u', 0, {"u", "ú", "ù", "ủ", "ũ", "ụ"}, {"U", "Ú", "Ù", "Ủ", "Ũ", "Ụ"}},
    {'u', 3, {"ư", "ứ", "ừ", "ử", "ữ", "ự"}, {"Ư", "Ứ", "Ừ", "Ử", "Ữ", "Ự"}},
    {'y', 0, {"y", "ý", "ỳ", "ỷ", "ỹ", "ỵ"}, {"Y", "Ý", "Ỳ", "Ỷ", "Ỹ", "Ỵ"}},
}};

} // namespace

VietnameseTelexEngine::VietnameseTelexEngine(TelexOptions options)
    : options_(options) {}

bool VietnameseTelexEngine::isVowelBase(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
}

std::string VietnameseTelexEngine::encodeLetter(const Letter &letter) {
    if (letter.base == 'd' && letter.mod == VowelMod::Stroke) {
        return letter.upper ? "Đ" : "đ";
    }
    if (isVowelBase(letter.base)) {
        const auto modVal = static_cast<unsigned char>(letter.mod);
        const auto toneIdx = static_cast<size_t>(letter.tone);
        for (const auto &row : kTelexVowelTable) {
            if (row.base == letter.base && row.mod == modVal) {
                return letter.upper ? row.upper[toneIdx] : row.lower[toneIdx];
            }
        }
    }
    char out = letter.base;
    if (letter.upper && out >= 'a' && out <= 'z') {
        out = static_cast<char>(out - 'a' + 'A');
    }
    return std::string(1, out);
}

void VietnameseTelexEngine::appendRawLetter(char ch) {
    Letter l;
    l.base = toLowerAscii(ch);
    l.upper = isUpperAscii(ch);
    letters_.push_back(l);
}

bool VietnameseTelexEngine::processChar(char ch) {
    if (options_.mode == DirectMode::Telex) {
        if (!isAsciiAlpha(ch)) {
            return false;
        }
        return processTelex(ch);
    }

    if (isAsciiAlpha(ch)) {
        rawKeys_.push_back(ch);
        lastEscapedKey_ = 0;
        appendRawLetter(ch);
        normalizeUoHorn();
        repositionTone();
        return true;
    }
    if (isAsciiDigit(ch) && !letters_.empty()) {
        return processVni(ch);
    }
    return false;
}

bool VietnameseTelexEngine::processTelex(char ch) {
    const char lower = toLowerAscii(ch);
    rawKeys_.push_back(ch);

    if (lastEscapedKey_ != 0 && lastEscapedKey_ == lower) {
        lastEscapedKey_ = 0;
        appendRawLetter(ch);
        repositionTone();
        return true;
    }
    lastEscapedKey_ = 0;

    bool handled = false;
    switch (lower) {
    case 'a':
        handled = applyCircumflex('a', ch);
        break;
    case 'e':
        handled = applyCircumflex('e', ch);
        break;
    case 'o':
        handled = applyCircumflex('o', ch);
        break;
    case 'd':
        handled = applyStroke(ch);
        break;
    case 'w':
        handled = applyHorn(0, ch);
        if (!handled) {
            handled = applyBreve(ch);
        }
        if (!handled) {
            Letter l;
            l.base = 'u';
            l.upper = isUpperAscii(ch);
            l.mod = VowelMod::Horn;
            letters_.push_back(l);
            transformed_ = true;
            handled = true;
        }
        break;
    case 's':
        handled = applyTone(Tone::Acute, ch);
        break;
    case 'f':
        handled = applyTone(Tone::Grave, ch);
        break;
    case 'r':
        handled = applyTone(Tone::Hook, ch);
        break;
    case 'x':
        handled = applyTone(Tone::Tilde, ch);
        break;
    case 'j':
        handled = applyTone(Tone::Dot, ch);
        break;
    case 'z':
        handled = removeTone();
        break;
    default:
        break;
    }

    if (!handled) {
        appendRawLetter(ch);
    }

    normalizeUoHorn();
    repositionTone();
    return true;
}

bool VietnameseTelexEngine::processVni(char ch) {
    rawKeys_.push_back(ch);

    if (lastEscapedKey_ != 0 && lastEscapedKey_ == ch) {
        lastEscapedKey_ = 0;
        appendRawLetter(ch);
        return true;
    }
    lastEscapedKey_ = 0;

    bool handled = false;
    switch (ch) {
    case '1':
        handled = applyTone(Tone::Acute, ch);
        break;
    case '2':
        handled = applyTone(Tone::Grave, ch);
        break;
    case '3':
        handled = applyTone(Tone::Hook, ch);
        break;
    case '4':
        handled = applyTone(Tone::Tilde, ch);
        break;
    case '5':
        handled = applyTone(Tone::Dot, ch);
        break;
    case '6':
        handled = applyCircumflex(0, ch);
        break;
    case '7':
        handled = applyHorn(0, ch);
        break;
    case '8':
        handled = applyBreve(ch);
        break;
    case '9':
        handled = applyStroke(ch);
        break;
    case '0':
        handled = removeTone();
        break;
    default:
        break;
    }

    if (!handled) {
        appendRawLetter(ch);
    }

    normalizeUoHorn();
    repositionTone();
    return true;
}

bool VietnameseTelexEngine::applyCircumflex(char targetBase, char rawCh) {
    for (int i = static_cast<int>(letters_.size()) - 1; i >= 0; --i) {
        auto &l = letters_[i];
        const bool match =
            (targetBase != 0)
                ? (l.base == targetBase)
                : (l.base == 'a' || l.base == 'e' || l.base == 'o');
        if (!match) {
            continue;
        }
        if (l.mod == VowelMod::Circumflex) {
            l.mod = VowelMod::None;
            appendRawLetter(rawCh);
            lastEscapedKey_ = toLowerAscii(rawCh);
            return true;
        }
        l.mod = VowelMod::Circumflex;
        transformed_ = true;
        return true;
    }
    return false;
}

bool VietnameseTelexEngine::applyBreve(char rawCh) {
    for (int i = static_cast<int>(letters_.size()) - 1; i >= 0; --i) {
        auto &l = letters_[i];
        if (l.base != 'a') {
            continue;
        }
        if (l.mod == VowelMod::Breve) {
            l.mod = VowelMod::None;
            appendRawLetter(rawCh);
            lastEscapedKey_ = toLowerAscii(rawCh);
            return true;
        }
        l.mod = VowelMod::Breve;
        transformed_ = true;
        return true;
    }
    return false;
}

bool VietnameseTelexEngine::applyHorn(char targetBase, char rawCh) {
    for (int i = static_cast<int>(letters_.size()) - 1; i >= 1; --i) {
        auto &prev = letters_[i - 1];
        auto &curr = letters_[i];
        if (prev.base == 'u' && curr.base == 'o') {
            const bool isQu = (i >= 2 && letters_[i - 2].base == 'q');
            if (!isQu) {
                if (prev.mod == VowelMod::Horn && curr.mod == VowelMod::Horn) {
                    prev.mod = VowelMod::None;
                    curr.mod = VowelMod::None;
                    appendRawLetter(rawCh);
                    lastEscapedKey_ = toLowerAscii(rawCh);
                    return true;
                }
                prev.mod = VowelMod::Horn;
                curr.mod = VowelMod::Horn;
                transformed_ = true;
                return true;
            }
        }
    }

    for (int i = static_cast<int>(letters_.size()) - 1; i >= 0; --i) {
        auto &l = letters_[i];
        const bool match = (targetBase != 0)
                               ? (l.base == targetBase)
                               : (l.base == 'o' || l.base == 'u');
        if (!match) {
            continue;
        }
        if (l.base == 'u' && i >= 1 && letters_[i - 1].base == 'q' &&
            i + 1 < static_cast<int>(letters_.size()) &&
            isVowelBase(letters_[i + 1].base)) {
            continue;
        }
        if (l.mod == VowelMod::Horn) {
            if (options_.mode == DirectMode::Telex &&
                toLowerAscii(rawCh) == 'w' && l.base == 'u' &&
                i == static_cast<int>(letters_.size()) - 1 &&
                rawKeys_.size() >= 2 &&
                toLowerAscii(rawKeys_[rawKeys_.size() - 2]) == 'w') {
                l.base = 'w';
                l.mod = VowelMod::None;
                lastEscapedKey_ = 'w';
                return true;
            }
            l.mod = VowelMod::None;
            appendRawLetter(rawCh);
            lastEscapedKey_ = toLowerAscii(rawCh);
            return true;
        }
        l.mod = VowelMod::Horn;
        transformed_ = true;
        return true;
    }
    return false;
}

bool VietnameseTelexEngine::applyStroke(char rawCh) {
    if (!letters_.empty() && letters_[0].base == 'd') {
        if (letters_[0].mod == VowelMod::Stroke) {
            letters_[0].mod = VowelMod::None;
            appendRawLetter(rawCh);
            lastEscapedKey_ = toLowerAscii(rawCh);
            return true;
        }
        letters_[0].mod = VowelMod::Stroke;
        transformed_ = true;
        return true;
    }
    return false;
}

bool VietnameseTelexEngine::applyTone(Tone tone, char rawCh) {
    const int targetIdx = findToneTargetIndex();
    if (targetIdx < 0) {
        return false;
    }

    Tone existingTone = Tone::None;
    for (auto &l : letters_) {
        if (l.tone != Tone::None) {
            existingTone = l.tone;
            l.tone = Tone::None;
        }
    }

    if (existingTone == tone) {
        appendRawLetter(rawCh);
        lastEscapedKey_ = toLowerAscii(rawCh);
        return true;
    }

    letters_[targetIdx].tone = tone;
    transformed_ = true;
    return true;
}

bool VietnameseTelexEngine::removeTone() {
    bool hadTone = false;
    for (auto &l : letters_) {
        if (l.tone != Tone::None) {
            l.tone = Tone::None;
            hadTone = true;
        }
    }
    if (hadTone) {
        transformed_ = true;
        return true;
    }
    return false;
}

void VietnameseTelexEngine::normalizeUoHorn() {
    for (size_t i = 0; i + 2 < letters_.size(); ++i) {
        auto &first = letters_[i];
        auto &second = letters_[i + 1];
        if (first.base == 'u' && first.mod == VowelMod::Horn &&
            second.base == 'o' && second.mod == VowelMod::None) {
            const bool isQu = (i >= 1 && letters_[i - 1].base == 'q');
            if (!isQu) {
                second.mod = VowelMod::Horn;
                transformed_ = true;
            }
        }
    }
}

std::vector<int>
VietnameseTelexEngine::collectVowelIndices(int &onsetEnd,
                                           int &codaStart) const {
    const int n = static_cast<int>(letters_.size());
    std::vector<int> vowels;
    onsetEnd = 0;
    codaStart = n;

    int i = 0;
    while (i < n && !isVowelBase(letters_[i].base)) {
        ++i;
    }
    if (i == 1 && n >= 3) {
        if ((letters_[0].base == 'q' && letters_[1].base == 'u' &&
             isVowelBase(letters_[2].base)) ||
            (letters_[0].base == 'g' && letters_[1].base == 'i' &&
             isVowelBase(letters_[2].base))) {
            i = 2;
        }
    }
    onsetEnd = i;

    while (i < n && isVowelBase(letters_[i].base)) {
        vowels.push_back(i);
        ++i;
    }
    codaStart = i;
    return vowels;
}

int VietnameseTelexEngine::findToneTargetIndex() const {
    int onsetEnd = 0;
    int codaStart = 0;
    const auto vowels = collectVowelIndices(onsetEnd, codaStart);
    if (vowels.empty()) {
        return -1;
    }
    if (vowels.size() == 1) {
        return vowels[0];
    }

    int lastModified = -1;
    for (int idx : vowels) {
        if (letters_[idx].mod != VowelMod::None) {
            lastModified = idx;
        }
    }
    if (lastModified >= 0) {
        return lastModified;
    }

    if (vowels.size() >= 3) {
        return vowels[1];
    }

    const bool hasCoda = codaStart < static_cast<int>(letters_.size());
    if (hasCoda) {
        return vowels[1];
    }

    const char v0 = letters_[vowels[0]].base;
    const char v1 = letters_[vowels[1]].base;
    if (options_.modernTonePlacement &&
        ((v0 == 'o' && (v1 == 'a' || v1 == 'e')) || (v0 == 'u' && v1 == 'y'))) {
        return vowels[1];
    }
    return vowels[0];
}

void VietnameseTelexEngine::repositionTone() {
    Tone activeTone = Tone::None;
    for (auto &l : letters_) {
        if (l.tone != Tone::None) {
            activeTone = l.tone;
            l.tone = Tone::None;
        }
    }
    if (activeTone == Tone::None) {
        return;
    }
    const int targetIdx = findToneTargetIndex();
    if (targetIdx >= 0) {
        letters_[targetIdx].tone = activeTone;
    }
}

bool VietnameseTelexEngine::isValidVietnameseSyllable() const {
    if (letters_.empty()) {
        return true;
    }
    int onsetEnd = 0;
    int codaStart = 0;
    const auto vowels = collectVowelIndices(onsetEnd, codaStart);
    if (vowels.empty() || vowels.size() > 3) {
        return false;
    }

    for (int i = codaStart; i < static_cast<int>(letters_.size()); ++i) {
        if (isVowelBase(letters_[i].base) || !isAsciiAlpha(letters_[i].base)) {
            return false;
        }
    }

    std::string onset;
    for (int i = 0; i < onsetEnd; ++i) {
        if (letters_[i].base == 'd' && letters_[i].mod == VowelMod::Stroke) {
            onset += "đ";
        } else {
            onset.push_back(letters_[i].base);
        }
    }
    if (std::find(kValidOnsets.begin(), kValidOnsets.end(), onset) ==
        kValidOnsets.end()) {
        return false;
    }

    std::string coda;
    for (int i = codaStart; i < static_cast<int>(letters_.size()); ++i) {
        coda.push_back(letters_[i].base);
    }
    if (std::find(kValidCodas.begin(), kValidCodas.end(), coda) ==
        kValidCodas.end()) {
        return false;
    }

    return true;
}

bool VietnameseTelexEngine::backspace() {
    if (letters_.empty()) {
        return false;
    }
    letters_.pop_back();
    editedByBackspace_ = true;
    lastEscapedKey_ = 0;
    if (letters_.empty()) {
        rawKeys_.clear();
        transformed_ = false;
        editedByBackspace_ = false;
    } else {
        repositionTone();
    }
    return true;
}

std::string VietnameseTelexEngine::preedit() const {
    std::string out;
    out.reserve(letters_.size() * 2);
    for (const auto &l : letters_) {
        out += encodeLetter(l);
    }
    return out;
}

std::string VietnameseTelexEngine::commit() {
    bool hasDiacritic = false;
    for (const auto &l : letters_) {
        if (l.mod != VowelMod::None || l.tone != Tone::None) {
            hasDiacritic = true;
            break;
        }
    }
    std::string result;
    if (options_.autoRestoreNonVietnamese && transformed_ && hasDiacritic &&
        !editedByBackspace_ && !isValidVietnameseSyllable()) {
        result = rawKeys_;
    } else {
        result = preedit();
    }
    reset();
    return result;
}

void VietnameseTelexEngine::reset() {
    letters_.clear();
    rawKeys_.clear();
    transformed_ = false;
    editedByBackspace_ = false;
    lastEscapedKey_ = 0;
}

} // namespace vos::vietnamese
