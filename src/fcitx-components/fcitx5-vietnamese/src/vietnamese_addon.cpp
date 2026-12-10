/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "vietnamese_addon.h"

#include <fcitx-utils/keysym.h>
#include <fcitx-utils/standardpaths.h>
#include <fcitx/candidatelist.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>

#include <memory>

namespace fcitx {

namespace {

class VietnameseCandidateWord : public CandidateWord {
public:
    VietnameseCandidateWord(VietnamesePinyinState *state, std::string text,
                            size_t consumedLen)
        : CandidateWord(Text(text)), state_(state), text_(std::move(text)),
          consumedLen_(consumedLen) {}

    void select(InputContext * /*inputContext*/) const override {
        state_->selectCandidate(text_, consumedLen_, true);
    }

private:
    VietnamesePinyinState *state_;
    std::string text_;
    size_t consumedLen_;
};

bool isAsciiLetterKey(const Key &key, char &outChar) {
    const auto sym = key.sym();
    if (sym >= FcitxKey_a && sym <= FcitxKey_z) {
        outChar = static_cast<char>('a' + (sym - FcitxKey_a));
        return true;
    }
    if (sym >= FcitxKey_A && sym <= FcitxKey_Z) {
        outChar = static_cast<char>('A' + (sym - FcitxKey_A));
        return true;
    }
    return false;
}

} // namespace

VietnamesePinyinState::VietnamesePinyinState(VietnamesePinyinAddon *addon,
                                             InputContext *ic)
    : addon_(addon), ic_(ic) {}

void VietnamesePinyinState::reset() {
    buffer_.clear();
    selectedParts_.clear();
    ic_->inputPanel().reset();
    ic_->updatePreedit();
    ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void VietnamesePinyinState::commitPendingAndClear(bool withTrailingSpace) {
    std::string result;
    for (size_t i = 0; i < selectedParts_.size(); ++i) {
        if (i > 0) {
            result.push_back(' ');
        }
        result += selectedParts_[i].second;
    }
    if (!buffer_.empty()) {
        const auto candidates = addon_->engine().lookup(buffer_);
        if (!result.empty()) {
            result.push_back(' ');
        }
        result += candidates.empty() ? buffer_ : candidates[0].text;
    }
    if (!result.empty()) {
        if (withTrailingSpace && *addon_->config().appendSpace) {
            result.push_back(' ');
        }
        ic_->commitString(result);
    }
    reset();
}

void VietnamesePinyinState::selectCandidate(const std::string &text,
                                            size_t consumedLen,
                                            bool allowTrailingSpace) {
    if (consumedLen >= buffer_.size()) {
        std::string result;
        for (size_t i = 0; i < selectedParts_.size(); ++i) {
            if (i > 0) {
                result.push_back(' ');
            }
            result += selectedParts_[i].second;
        }
        if (!result.empty()) {
            result.push_back(' ');
        }
        result += text;
        if (allowTrailingSpace && *addon_->config().appendSpace) {
            result.push_back(' ');
        }
        ic_->commitString(result);
        reset();
        return;
    }

    // Partial selection (just like Chinese Pinyin): keep remaining buffer and
    // show candidates for the rest.
    std::string consumedRaw = buffer_.substr(0, consumedLen);
    buffer_.erase(0, consumedLen);
    selectedParts_.emplace_back(std::move(consumedRaw), text);
    updateUI();
}

void VietnamesePinyinState::updateUI() {
    auto &panel = ic_->inputPanel();
    panel.reset();

    if (buffer_.empty() && selectedParts_.empty()) {
        ic_->updatePreedit();
        ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
        return;
    }

    const auto candidates = addon_->engine().lookup(buffer_);

    std::string preeditStr;
    for (size_t i = 0; i < selectedParts_.size(); ++i) {
        if (i > 0) {
            preeditStr.push_back(' ');
        }
        preeditStr += selectedParts_[i].second;
    }
    if (!buffer_.empty()) {
        if (!preeditStr.empty()) {
            preeditStr.push_back(' ');
        }
        preeditStr += buffer_;
    }

    Text preedit(preeditStr, TextFormatFlag::Underline);
    preedit.setCursor(static_cast<int>(preeditStr.size()));
    if (ic_->capabilityFlags().test(CapabilityFlag::Preedit)) {
        panel.setClientPreedit(preedit);
    } else {
        panel.setPreedit(preedit);
    }

    if (!candidates.empty()) {
        auto candidateList = std::make_unique<CommonCandidateList>();
        candidateList->setPageSize(*addon_->config().pageSize);
        candidateList->setLayoutHint(CandidateLayoutHint::NotSet);
        candidateList->setSelectionKey(addon_->selectionKeys());
        candidateList->setCursorPositionAfterPaging(
            CursorPositionAfterPaging::ResetToFirst);
        for (const auto &cand : candidates) {
            candidateList->append<VietnameseCandidateWord>(this, cand.text,
                                                           cand.consumedLen);
        }
        candidateList->setGlobalCursorIndex(0);
        panel.setCandidateList(std::move(candidateList));
    }

    ic_->updatePreedit();
    ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void VietnamesePinyinState::keyEvent(KeyEvent &event) {
    if (event.isRelease()) {
        return;
    }

    const Key key = event.key();

    // Never intercept shortcuts with Ctrl, Alt, or Super.
    if (key.states().testAny(KeyStates{KeyState::Ctrl, KeyState::Alt,
                                       KeyState::Super})) {
        if (!buffer_.empty() || !selectedParts_.empty()) {
            commitPendingAndClear(false);
        }
        return;
    }

    const bool composing = !buffer_.empty() || !selectedParts_.empty();

    if (composing) {
        auto candidateList = ic_->inputPanel().candidateList();

        // Number keys 1..pageSize select candidates directly.
        if (candidateList && !candidateList->empty()) {
            const int idx = key.keyListIndex(addon_->selectionKeys());
            if (idx >= 0 && idx < candidateList->size()) {
                candidateList->candidate(idx).select(ic_);
                event.filterAndAccept();
                return;
            }
        }

        // Space selects highlighted candidate (default #1).
        if (key.check(FcitxKey_space)) {
            if (candidateList && !candidateList->empty()) {
                const int cursor =
                    candidateList->cursorIndex() >= 0
                        ? candidateList->cursorIndex()
                        : 0;
                candidateList->candidate(cursor).select(ic_);
            } else {
                commitPendingAndClear(true);
            }
            event.filterAndAccept();
            return;
        }

        // Enter commits raw ASCII text (same as Chinese Pinyin).
        if (key.check(FcitxKey_Return) || key.check(FcitxKey_KP_Enter)) {
            std::string raw;
            for (const auto &part : selectedParts_) {
                raw += part.first;
            }
            raw += buffer_;
            if (!raw.empty()) {
                ic_->commitString(raw);
            }
            reset();
            event.filterAndAccept();
            return;
        }

        // Escape cancels composition.
        if (key.check(FcitxKey_Escape)) {
            reset();
            event.filterAndAccept();
            return;
        }

        // Backspace deletes last char in buffer, or reverts last partial pick.
        if (key.check(FcitxKey_BackSpace)) {
            if (!buffer_.empty()) {
                buffer_.pop_back();
            } else if (!selectedParts_.empty()) {
                buffer_ = selectedParts_.back().first;
                selectedParts_.pop_back();
            }
            updateUI();
            event.filterAndAccept();
            return;
        }

        // Candidate paging: PageUp / PageDown / '-' / '='.
        if (candidateList) {
            if (auto *pageable = candidateList->toPageable()) {
                if (key.check(FcitxKey_Page_Down) ||
                    key.check(FcitxKey_equal)) {
                    if (pageable->hasNext()) {
                        pageable->next();
                        ic_->updateUserInterface(
                            UserInterfaceComponent::InputPanel);
                    }
                    event.filterAndAccept();
                    return;
                }
                if (key.check(FcitxKey_Page_Up) || key.check(FcitxKey_minus)) {
                    if (pageable->hasPrev()) {
                        pageable->prev();
                        ic_->updateUserInterface(
                            UserInterfaceComponent::InputPanel);
                    }
                    event.filterAndAccept();
                    return;
                }
            }
            if (auto *movable = candidateList->toCursorMovable()) {
                if (key.check(FcitxKey_Down) || key.check(FcitxKey_Right) ||
                    key.check(FcitxKey_Tab)) {
                    movable->nextCandidate();
                    ic_->updateUserInterface(
                        UserInterfaceComponent::InputPanel);
                    event.filterAndAccept();
                    return;
                }
                if (key.check(FcitxKey_Up) || key.check(FcitxKey_Left)) {
                    movable->prevCandidate();
                    ic_->updateUserInterface(
                        UserInterfaceComponent::InputPanel);
                    event.filterAndAccept();
                    return;
                }
            }
        }
    }

    // Printable ASCII letters extend the Pinyin buffer.
    char ch = 0;
    if (isAsciiLetterKey(key, ch)) {
        buffer_.push_back(ch);
        updateUI();
        event.filterAndAccept();
        return;
    }

    // Any other non-modifier key while composing commits the top candidate
    // without trailing space, then lets the key (e.g. punctuation) pass through.
    if (composing && !key.isModifier()) {
        commitPendingAndClear(false);
    }
}

VietnamesePinyinAddon::VietnamesePinyinAddon(Instance *instance)
    : instance_(instance),
      factory_([this](InputContext &ic) {
          return new VietnamesePinyinState(this, &ic);
      }) {
    for (int i = 1; i <= 9; ++i) {
        selectionKeys_.emplace_back(static_cast<KeySym>(FcitxKey_0 + i));
    }
    instance_->inputContextManager().registerProperty("vietnamesePinyinState",
                                                      &factory_);

    const auto dictPath = StandardPaths::global().locate(
        StandardPathsType::PkgData, "vietnamese/vi_pinyin.dict");
    if (!dictPath.empty()) {
        engine_.loadDictionary(dictPath.string());
    }
    reloadConfig();
}

void VietnamesePinyinAddon::applyConfigToEngine() {
    vos::vietnamese::EngineOptions opts;
    opts.modernTonePlacement = *config_.modernTone;
    opts.maxCandidates = 60;
    engine_.setOptions(opts);
}

void VietnamesePinyinAddon::reloadConfig() {
    readAsIni(config_, "conf/vietnamese.conf");
    applyConfigToEngine();
}

void VietnamesePinyinAddon::setConfig(const RawConfig &config) {
    config_.load(config, true);
    safeSaveAsIni(config_, "conf/vietnamese.conf");
    applyConfigToEngine();
}

void VietnamesePinyinAddon::keyEvent(const InputMethodEntry & /*entry*/,
                                     KeyEvent &keyEvent) {
    auto *ic = keyEvent.inputContext();
    auto *state = ic->propertyFor(&factory_);
    state->keyEvent(keyEvent);
}

void VietnamesePinyinAddon::activate(const InputMethodEntry & /*entry*/,
                                     InputContextEvent & /*event*/) {}

void VietnamesePinyinAddon::deactivate(const InputMethodEntry & /*entry*/,
                                       InputContextEvent &event) {
    auto *ic = event.inputContext();
    auto *state = ic->propertyFor(&factory_);
    state->reset();
}

void VietnamesePinyinAddon::reset(const InputMethodEntry & /*entry*/,
                                  InputContextEvent &event) {
    auto *ic = event.inputContext();
    auto *state = ic->propertyFor(&factory_);
    state->reset();
}

} // namespace fcitx

FCITX_ADDON_FACTORY_V2(vietnamese, fcitx::VietnamesePinyinFactory);
