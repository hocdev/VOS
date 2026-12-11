/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "vietnamese_addon.h"

#include <fcitx-utils/keysym.h>
#include <fcitx-utils/standardpaths.h>
#include <fcitx/candidatelist.h>
#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputpanel.h>
#include <fcitx/userinterfacemanager.h>

#include <algorithm>
#include <memory>

namespace fcitx {

namespace {

class VietnameseCandidateWord : public CandidateWord {
public:
    VietnameseCandidateWord(VietnameseState *state, std::string text,
                            size_t consumedLen)
        : CandidateWord(Text(text)), state_(state), text_(std::move(text)),
          consumedLen_(consumedLen) {}

    void select(InputContext * /*inputContext*/) const override {
        state_->selectCandidate(text_, consumedLen_, true);
    }

private:
    VietnameseState *state_;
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

bool isAsciiDigitKey(const Key &key, char &outChar) {
    const auto sym = key.sym();
    if (sym >= FcitxKey_0 && sym <= FcitxKey_9) {
        outChar = static_cast<char>('0' + (sym - FcitxKey_0));
        return true;
    }
    return false;
}

} // namespace

VietnameseState::VietnameseState(VietnameseAddon *addon, InputContext *ic)
    : addon_(addon), ic_(ic) {
    syncOptions();
}

void VietnameseState::syncOptions() {
    vos::vietnamese::TelexOptions opts;
    opts.mode = (*addon_->config().inputMode == VietnameseInputMode::VNI)
                    ? vos::vietnamese::DirectMode::VNI
                    : vos::vietnamese::DirectMode::Telex;
    opts.modernTonePlacement = *addon_->config().modernTone;
    opts.autoRestoreNonVietnamese = *addon_->config().autoRestore;
    telexEngine_.setOptions(opts);
}

void VietnameseState::reset() {
    telexEngine_.reset();
    buffer_.clear();
    selectedParts_.clear();
    ic_->inputPanel().reset();
    ic_->updatePreedit();
    ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void VietnameseState::finishComposition() {
    if (!buffer_.empty() || !selectedParts_.empty()) {
        commitBinhAmAndClear(false);
    } else if (!telexEngine_.empty()) {
        commitDirectAndClear();
    }
}

void VietnameseState::commitDirectAndClear() {
    if (!telexEngine_.empty()) {
        std::string text = telexEngine_.commit();
        if (!text.empty()) {
            ic_->commitString(text);
        }
    }
    ic_->inputPanel().reset();
    ic_->updatePreedit();
    ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void VietnameseState::updateDirectUI() {
    auto &panel = ic_->inputPanel();
    panel.reset();

    if (telexEngine_.empty()) {
        ic_->updatePreedit();
        ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
        return;
    }

    const std::string preeditStr = telexEngine_.preedit();
    Text preedit(preeditStr, *addon_->config().noUnderline
                                 ? TextFormatFlag::NoFlag
                                 : TextFormatFlag::Underline);
    preedit.setCursor(static_cast<int>(preeditStr.size()));
    if (ic_->capabilityFlags().test(CapabilityFlag::Preedit)) {
        panel.setClientPreedit(preedit);
    } else {
        panel.setPreedit(preedit);
    }
    ic_->updatePreedit();
    ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void VietnameseState::handleDirectKeyEvent(KeyEvent &event) {
    const Key key = event.key();

    if (key.states().testAny(KeyStates{KeyState::Ctrl, KeyState::Alt,
                                       KeyState::Super})) {
        commitDirectAndClear();
        return;
    }

    if (key.check(FcitxKey_BackSpace)) {
        if (telexEngine_.backspace()) {
            updateDirectUI();
            event.filterAndAccept();
        }
        return;
    }

    if (key.check(FcitxKey_Escape)) {
        if (!telexEngine_.empty()) {
            reset();
            event.filterAndAccept();
        }
        return;
    }

    char ch = 0;
    const bool isLetter = isAsciiLetterKey(key, ch);
    const bool isVniDigit =
        (*addon_->config().inputMode == VietnameseInputMode::VNI) &&
        !telexEngine_.empty() && isAsciiDigitKey(key, ch);

    if ((isLetter || isVniDigit) && telexEngine_.processChar(ch)) {
        updateDirectUI();
        event.filterAndAccept();
        return;
    }

    if (!telexEngine_.empty() && !key.isModifier()) {
        commitDirectAndClear();
    }
}

void VietnameseState::commitBinhAmAndClear(bool withTrailingSpace) {
    std::string result;
    for (size_t i = 0; i < selectedParts_.size(); ++i) {
        if (i > 0) {
            result.push_back(' ');
        }
        result += selectedParts_[i].second;
    }
    if (!buffer_.empty()) {
        const auto candidates = addon_->binhAmEngine().lookup(buffer_);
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

void VietnameseState::selectCandidate(const std::string &text,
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

    std::string consumedRaw = buffer_.substr(0, consumedLen);
    buffer_.erase(0, consumedLen);
    selectedParts_.emplace_back(std::move(consumedRaw), text);
    updateBinhAmUI();
}

void VietnameseState::updateBinhAmUI() {
    auto &panel = ic_->inputPanel();
    panel.reset();

    if (buffer_.empty() && selectedParts_.empty()) {
        ic_->updatePreedit();
        ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
        return;
    }

    const auto candidates = addon_->binhAmEngine().lookup(buffer_);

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

    Text preedit(preeditStr, *addon_->config().noUnderline
                                 ? TextFormatFlag::NoFlag
                                 : TextFormatFlag::Underline);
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

void VietnameseState::handleBinhAmKeyEvent(KeyEvent &event) {
    const Key key = event.key();

    if (key.states().testAny(KeyStates{KeyState::Ctrl, KeyState::Alt,
                                       KeyState::Super})) {
        if (!buffer_.empty() || !selectedParts_.empty()) {
            commitBinhAmAndClear(false);
        }
        return;
    }

    const bool composing = !buffer_.empty() || !selectedParts_.empty();

    if (composing) {
        auto candidateList = ic_->inputPanel().candidateList();

        if (candidateList && !candidateList->empty()) {
            const int idx = key.keyListIndex(addon_->selectionKeys());
            if (idx >= 0 && idx < candidateList->size()) {
                candidateList->candidate(idx).select(ic_);
                event.filterAndAccept();
                return;
            }
        }

        if (key.check(FcitxKey_space)) {
            if (candidateList && !candidateList->empty()) {
                const int cursor = candidateList->cursorIndex() >= 0
                                       ? candidateList->cursorIndex()
                                       : 0;
                candidateList->candidate(cursor).select(ic_);
            } else {
                commitBinhAmAndClear(true);
            }
            event.filterAndAccept();
            return;
        }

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

        if (key.check(FcitxKey_Escape)) {
            reset();
            event.filterAndAccept();
            return;
        }

        if (key.check(FcitxKey_BackSpace)) {
            if (!buffer_.empty()) {
                buffer_.pop_back();
            } else if (!selectedParts_.empty()) {
                buffer_ = selectedParts_.back().first;
                selectedParts_.pop_back();
            }
            updateBinhAmUI();
            event.filterAndAccept();
            return;
        }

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

    char ch = 0;
    if (isAsciiLetterKey(key, ch)) {
        buffer_.push_back(ch);
        updateBinhAmUI();
        event.filterAndAccept();
        return;
    }

    if (composing && !key.isModifier()) {
        commitBinhAmAndClear(false);
    }
}

void VietnameseState::keyEvent(KeyEvent &event) {
    if (event.isRelease()) {
        return;
    }
    syncOptions();
    if (*addon_->config().inputMode == VietnameseInputMode::BinhAm) {
        handleBinhAmKeyEvent(event);
    } else {
        handleDirectKeyEvent(event);
    }
}

VietnameseAddon::VietnameseAddon(Instance *instance)
    : instance_(instance),
      factory_([this](InputContext &ic) {
          return new VietnameseState(this, &ic);
      }) {
    for (int i = 1; i <= 9; ++i) {
        selectionKeys_.emplace_back(static_cast<KeySym>(FcitxKey_0 + i));
    }
    instance_->inputContextManager().registerProperty("vietnameseState",
                                                      &factory_);

    const auto dictPath = StandardPaths::global().locate(
        StandardPathsType::PkgData, "vietnamese/vi_pinyin.dict");
    if (!dictPath.empty()) {
        binhAmEngine_.loadDictionary(dictPath.string());
    }

    constexpr VietnameseInputMode modes[]{
        VietnameseInputMode::Telex, VietnameseInputMode::VNI,
        VietnameseInputMode::BinhAm};
    const char *labels[]{_("Telex"), _("VNI"), _("Bính âm")};
    for (size_t i = 0; i < modeActions_.size(); ++i) {
        auto &action = modeActions_[i];
        action.setShortText(labels[i]);
        action.setCheckable(true);
        action.connect<SimpleAction::Activated>(
            [this, mode = modes[i]](InputContext *ic) {
                if (*config_.inputMode != mode) {
                    instance_->inputContextManager().foreach(
                        [this](InputContext *context) {
                            context->propertyFor(&factory_)->finishComposition();
                            return true;
                        });
                    config_.inputMode.setValue(mode);
                    safeSaveAsIni(config_, "conf/vietnamese.conf");
                    applyConfigToEngines();
                }
                instance_->setCurrentInputMethod(ic, "vietnamese", false);
            });
        instance_->userInterfaceManager().registerAction(&action);
        modeMenu_.addAction(&action);
    }
    modeMenuAction_.setShortText(_("Kiểu gõ"));
    modeMenuAction_.setMenu(&modeMenu_);
    instance_->userInterfaceManager().registerAction(&modeMenuAction_);
    reloadConfig();

    contextCreated_ = instance_->watchEvent<EventType::InputContextCreated>(
        EventWatcherPhase::Default,
        [this](InputContextCreatedEvent &event) {
            updateModeMenu(event.inputContext());
        });
    groupChanged_ = instance_->watchEvent<EventType::InputMethodGroupChanged>(
        EventWatcherPhase::Default, [this](InputMethodGroupChangedEvent &) {
            instance_->inputContextManager().foreach([this](InputContext *ic) {
                updateModeMenu(ic);
                return true;
            });
        });
    instance_->inputContextManager().foreach([this](InputContext *ic) {
        updateModeMenu(ic);
        return true;
    });
}

void VietnameseAddon::updateModeMenu(InputContext *ic) {
    const auto &manager = instance_->inputMethodManager();
    const bool hasVietnamese =
        manager.groupCount() > 0 &&
        std::ranges::any_of(manager.currentGroup().inputMethodList(),
                            [](const InputMethodGroupItem &item) {
                                return item.name() == "vietnamese";
                            });
    if (hasVietnamese) {
        ic->statusArea().addAction(StatusGroup::AfterInputMethod,
                                   &modeMenuAction_);
    } else {
        ic->statusArea().removeAction(&modeMenuAction_);
    }
}

void VietnameseAddon::applyConfigToEngines() {
    vos::vietnamese::EngineOptions opts;
    opts.modernTonePlacement = *config_.modernTone;
    opts.maxCandidates = 60;
    binhAmEngine_.setOptions(opts);
    for (size_t i = 0; i < modeActions_.size(); ++i) {
        modeActions_[i].setChecked(i == static_cast<size_t>(*config_.inputMode));
    }
    instance_->inputContextManager().foreach([this](InputContext *ic) {
        modeMenuAction_.update(ic);
        return true;
    });
}

void VietnameseAddon::reloadConfig() {
    readAsIni(config_, "conf/vietnamese.conf");
    applyConfigToEngines();
}

void VietnameseAddon::setConfig(const RawConfig &config) {
    config_.load(config, true);
    safeSaveAsIni(config_, "conf/vietnamese.conf");
    applyConfigToEngines();
}

std::string VietnameseAddon::subMode(const InputMethodEntry & /*entry*/,
                                     InputContext & /*inputContext*/) {
    switch (*config_.inputMode) {
    case VietnameseInputMode::Telex:
        return "Telex";
    case VietnameseInputMode::VNI:
        return "VNI";
    case VietnameseInputMode::BinhAm:
        return "Bính âm";
    }
    return "Telex";
}

void VietnameseAddon::keyEvent(const InputMethodEntry & /*entry*/,
                               KeyEvent &keyEvent) {
    auto *ic = keyEvent.inputContext();
    auto *state = ic->propertyFor(&factory_);
    state->keyEvent(keyEvent);
}

void VietnameseAddon::activate(const InputMethodEntry & /*entry*/,
                               InputContextEvent & /*event*/) {}

void VietnameseAddon::deactivate(const InputMethodEntry & /*entry*/,
                                 InputContextEvent &event) {
    auto *ic = event.inputContext();
    auto *state = ic->propertyFor(&factory_);
    if (event.type() == EventType::InputContextSwitchInputMethod &&
        static_cast<InputContextSwitchInputMethodEvent &>(event).reason() ==
            InputMethodSwitchedReason::Trigger) {
        state->finishComposition();
    } else {
        state->reset();
    }
}

void VietnameseAddon::reset(const InputMethodEntry & /*entry*/,
                            InputContextEvent &event) {
    auto *ic = event.inputContext();
    auto *state = ic->propertyFor(&factory_);
    state->reset();
}

} // namespace fcitx

FCITX_ADDON_FACTORY_V2(vietnamese, fcitx::VietnameseFactory);
