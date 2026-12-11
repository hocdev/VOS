/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef FCITX5_VIETNAMESE_ADDON_H
#define FCITX5_VIETNAMESE_ADDON_H

#include "telex_engine.h"
#include "vietnamese_engine.h"

#include <fcitx-config/configuration.h>
#include <fcitx-config/enum.h>
#include <fcitx-config/iniparser.h>
#include <fcitx-utils/i18n.h>
#include <fcitx-utils/key.h>
#include <fcitx/action.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>
#include <fcitx/menu.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace fcitx {

enum class VietnameseInputMode {
    Telex = 0,
    VNI = 1,
    BinhAm = 2,
};

FCITX_CONFIG_ENUM_NAME_WITH_I18N(VietnameseInputMode, N_("Telex"), N_("VNI"),
                                 N_("Bính âm"));

FCITX_CONFIGURATION(
    VietnameseConfig,
    OptionWithAnnotation<VietnameseInputMode, VietnameseInputModeI18NAnnotation>
        inputMode{this, "InputMode", _("Kiểu gõ"), VietnameseInputMode::Telex};
    Option<bool> noUnderline{this, "NoUnderline", _("Gõ không gạch chân"),
                             true};
    Option<bool> modernTone{this, "ModernTone", _("Bỏ dấu kiểu mới (oà, uý)"),
                            true};
    Option<bool> autoRestore{
        this, "AutoRestore",
        _("Tự khôi phục từ không phải tiếng Việt (Telex/VNI)"), true};
    Option<int, IntConstrain> pageSize{
        this, "PageSize", _("Số ứng viên mỗi trang (Bính âm)"), 7,
        IntConstrain(3, 9)};
    Option<bool> appendSpace{
        this, "AppendSpace",
        _("Tự động thêm dấu cách sau khi chọn từ (Bính âm)"), true};
);

class VietnameseAddon;

class VietnameseState : public InputContextProperty {
public:
    VietnameseState(VietnameseAddon *addon, InputContext *ic);

    void keyEvent(KeyEvent &event);
    void reset();
    void finishComposition();
    void syncOptions();
    void selectCandidate(const std::string &text, size_t consumedLen,
                         bool allowTrailingSpace);

private:
    void handleDirectKeyEvent(KeyEvent &event);
    void handleBinhAmKeyEvent(KeyEvent &event);
    void updateDirectUI();
    void updateBinhAmUI();
    void commitDirectAndClear();
    void commitBinhAmAndClear(bool withTrailingSpace);

    VietnameseAddon *addon_;
    InputContext *ic_;

    // Direct mode (Telex / VNI) state
    vos::vietnamese::VietnameseTelexEngine telexEngine_;

    // Candidate mode (Bính âm) state
    std::string buffer_;
    std::vector<std::pair<std::string, std::string>> selectedParts_;
};

class VietnameseAddon : public InputMethodEngine {
public:
    explicit VietnameseAddon(Instance *instance);

    void keyEvent(const InputMethodEntry &entry, KeyEvent &keyEvent) override;
    void activate(const InputMethodEntry &entry,
                  InputContextEvent &event) override;
    void deactivate(const InputMethodEntry &entry,
                    InputContextEvent &event) override;
    void reset(const InputMethodEntry &entry,
               InputContextEvent &event) override;
    std::string subMode(const InputMethodEntry &entry,
                        InputContext &inputContext) override;

    const Configuration *getConfig() const override { return &config_; }
    void setConfig(const RawConfig &config) override;
    void reloadConfig() override;

    const VietnameseConfig &config() const { return config_; }
    const vos::vietnamese::VietnamesePinyinEngine &binhAmEngine() const {
        return binhAmEngine_;
    }
    const KeyList &selectionKeys() const { return selectionKeys_; }

private:
    void applyConfigToEngines();
    void updateModeMenu(InputContext *ic);

    Instance *instance_;
    VietnameseConfig config_;
    vos::vietnamese::VietnamesePinyinEngine binhAmEngine_;
    FactoryFor<VietnameseState> factory_;
    KeyList selectionKeys_;
    std::array<SimpleAction, 3> modeActions_;
    Menu modeMenu_;
    SimpleAction modeMenuAction_;
    std::unique_ptr<HandlerTableEntry<EventHandler>> contextCreated_;
    std::unique_ptr<HandlerTableEntry<EventHandler>> groupChanged_;
};

class VietnameseFactory : public AddonFactory {
public:
    AddonInstance *create(AddonManager *manager) override {
        return new VietnameseAddon(manager->instance());
    }
};

} // namespace fcitx

#endif // FCITX5_VIETNAMESE_ADDON_H
