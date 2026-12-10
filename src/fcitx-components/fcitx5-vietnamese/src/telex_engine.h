/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef FCITX5_VIETNAMESE_TELEX_ENGINE_H
#define FCITX5_VIETNAMESE_TELEX_ENGINE_H

#include <string>
#include <vector>

namespace vos::vietnamese {

enum class DirectMode {
    Telex = 0,
    VNI = 1,
};

struct TelexOptions {
    DirectMode mode = DirectMode::Telex;
    bool modernTonePlacement = true;
    bool autoRestoreNonVietnamese = true;
};

class VietnameseTelexEngine {
public:
    explicit VietnameseTelexEngine(TelexOptions options = {});

    void setOptions(const TelexOptions &options) { options_ = options; }
    const TelexOptions &options() const { return options_; }

    bool processChar(char ch);
    bool backspace();
    std::string commit();
    void reset();

    bool empty() const { return letters_.empty(); }
    std::string preedit() const;
    const std::string &rawKeys() const { return rawKeys_; }

private:
    enum class VowelMod : unsigned char {
        None = 0,
        Circumflex, // â, ê, ô
        Breve,      // ă
        Horn,       // ơ, ư
        Stroke,     // đ
    };

    enum class Tone : unsigned char {
        None = 0,
        Acute, // sắc
        Grave, // huyền
        Hook,  // hỏi
        Tilde, // ngã
        Dot,   // nặng
    };

    struct Letter {
        char base = 0;
        bool upper = false;
        VowelMod mod = VowelMod::None;
        Tone tone = Tone::None;
    };

    bool processTelex(char ch);
    bool processVni(char ch);

    bool applyCircumflex(char targetBase, char rawCh);
    bool applyBreve(char rawCh);
    bool applyHorn(char targetBase, char rawCh);
    bool applyStroke(char rawCh);
    bool applyTone(Tone tone, char rawCh);
    bool removeTone();

    void normalizeUoHorn();
    void repositionTone();
    int findToneTargetIndex() const;
    std::vector<int> collectVowelIndices(int &onsetEnd, int &codaStart) const;
    bool isValidVietnameseSyllable() const;
    void appendRawLetter(char ch);

    static bool isVowelBase(char c);
    static std::string encodeLetter(const Letter &letter);

    TelexOptions options_;
    std::vector<Letter> letters_;
    std::string rawKeys_;
    bool transformed_ = false;
    bool editedByBackspace_ = false;
    char lastEscapedKey_ = 0;
};

} // namespace vos::vietnamese

#endif // FCITX5_VIETNAMESE_TELEX_ENGINE_H
