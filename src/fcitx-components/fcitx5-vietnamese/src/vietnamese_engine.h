/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef FCITX5_VIETNAMESE_ENGINE_H
#define FCITX5_VIETNAMESE_ENGINE_H

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace vos::vietnamese {

struct Candidate {
    std::string text;
    size_t consumedLen = 0;
};

struct EngineOptions {
    bool modernTonePlacement = true;
    size_t maxCandidates = 60;
};

class VietnamesePinyinEngine {
public:
    explicit VietnamesePinyinEngine(EngineOptions options = {});

    void setOptions(const EngineOptions &options) { options_ = options; }
    const EngineOptions &options() const { return options_; }

    // Load dictionary entries from a UTF-8 file:
    //   <ascii_key>\t<cand1>|<cand2>|...
    bool loadDictionary(const std::string &filePath);

    // Load dictionary from an in-memory string (useful for tests).
    void loadDictionaryFromString(const std::string &content);

    // Query ranked Vietnamese candidates for an unaccented ASCII input string.
    std::vector<Candidate> lookup(const std::string &input) const;

    // Generate all valid Vietnamese accented variants for a single unaccented
    // lowercase syllable (e.g. "duong" -> "duong", "dương", "đường", ...).
    std::vector<std::string> generateSyllableVariants(
        const std::string &lowerSyllable) const;

    // Segment a continuous ASCII string into Vietnamese syllables/phrases
    // (e.g. "xinchao" -> ["xin", "chao"] or ["xinchao"]).
    std::vector<std::string> segment(const std::string &lowerInput) const;

    bool isKnownOrValidSyllable(const std::string &lowerSyllable) const;

private:
    enum class CaseMode {
        Lower,
        Capitalized,
        AllUpper,
    };

    static CaseMode detectCase(const std::string &input);
    static std::string toLowerAscii(const std::string &input);
    static std::string applyCase(const std::string &utf8Text, CaseMode mode);

    std::unordered_map<std::string, std::vector<std::string>> dict_;
    std::vector<std::string> sortedKeys_;
    size_t maxKeyLen_ = 0;
    EngineOptions options_;
};

} // namespace vos::vietnamese

#endif // FCITX5_VIETNAMESE_ENGINE_H
