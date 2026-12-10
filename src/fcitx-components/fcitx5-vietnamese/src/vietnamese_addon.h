/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef FCITX5_VIETNAMESE_ADDON_H
#define FCITX5_VIETNAMESE_ADDON_H

#include "vietnamese_engine.h"

#include <fcitx-config/configuration.h>
#include <fcitx-config/iniparser.h>
#include <fcitx-utils/i18n.h>
#include <fcitx-utils/key.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>

#include <string>
#include <vector>

namespace fcitx {

FCITX_CONFIGURATION(
    VietnamesePinyinConfig,
    Option<int, IntConstrain> pageSize{
        this, "PageSize", _("Số ứng viên mỗi trang"), 7, IntConstrain(3, 9)};
    Option<bool> modernTone{this, "ModernTone", _("Bỏ dấu kiểu mới (oà, uý)"),
                            true};
    Option<bool> appendSpace{
        this, "AppendSpace", _("Tự động thêm dấu cách sau khi chọn từ"), true};
);

class VietnamesePinyinAddon;

class VietnamesePinyinState : public InputContextProperty {
public:
    VietnamesePinyinState(VietnamesePinyinAddon *addon, InputContext *ic);

    void keyEvent(KeyEvent &event);
    void reset();
    void selectCandidate(const std::string &text, size_t consumedLen,
                         bool allowTrailingSpace);

private:
    void updateUI();
    void commitPendingAndClear(bool withTrailingSpace);

    VietnamesePinyinAddon *addon_;
    InputContext *ic_;
    std::string buffer_;
    std::vector<std::pair<std::string, std::string>> selectedParts_;
};

class VietnamesePinyinAddon : public InputMethodEngine {
public:
    explicit VietnamesePinyinAddon(Instance *instance);

    void keyEvent(const InputMethodEntry &entry, KeyEvent &keyEvent) override;
    void activate(const InputMethodEntry &entry,
                  InputContextEvent &event) override;
    void deactivate(const InputMethodEntry &entry,
                    InputContextEvent &event) override;
    void reset(const InputMethodEntry &entry,
               InputContextEvent &event) override;

    const Configuration *getConfig() const override { return &config_; }
    void setConfig(const RawConfig &config) override;
    void reloadConfig() override;

    const VietnamesePinyinConfig &config() const { return config_; }
    const vos::vietnamese::VietnamesePinyinEngine &engine() const {
        return engine_;
    }
    const KeyList &selectionKeys() const { return selectionKeys_; }

private:
    void applyConfigToEngine();

    Instance *instance_;
    VietnamesePinyinConfig config_;
    vos::vietnamese::VietnamesePinyinEngine engine_;
    FactoryFor<VietnamesePinyinState> factory_;
    KeyList selectionKeys_;
};

class VietnamesePinyinFactory : public AddonFactory {
public:
    AddonInstance *create(AddonManager *manager) override {
        return new VietnamesePinyinAddon(manager->instance());
    }
};

} // namespace fcitx

#endif // FCITX5_VIETNAMESE_ADDON_H
