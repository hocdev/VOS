/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "vietnamese_engine.h"

#include <cassert>
#include <iostream>

int main() {
    vos::vietnamese::VietnamesePinyinEngine engine;
    engine.loadDictionaryFromString(
        "viet\tViệt|viết|việt\n"
        "nam\tnăm|nam|nằm\n"
        "vietnam\tViệt Nam|viết năm\n"
        "xin\txin|xịn\n"
        "chao\tchào|cháo|chảo\n"
        "xinchao\txin chào\n"
        "tieng\ttiếng\n"
        "tiengviet\ttiếng Việt\n"
        "nguoi\tngười|nguội\n"
        "toi\ttôi|tối|tới\n"
        "la\tlà|lá|lạ\n");

    // 1. Exact phrase match
    auto c1 = engine.lookup("xinchao");
    assert(!c1.empty());
    assert(c1[0].text == "xin chào");
    assert(c1[0].consumedLen == 7);

    // 2. Multi-syllable segmentation
    auto c2 = engine.lookup("toilanguoivietnam");
    assert(!c2.empty());
    assert(c2[0].text == "tôi là người Việt Nam");
    assert(c2[0].consumedLen == 17);

    // 3. Capitalization preservation
    auto c3 = engine.lookup("Xinchao");
    assert(!c3.empty());
    assert(c3[0].text == "Xin chào");

    auto c4 = engine.lookup("VIETNAM");
    assert(!c4.empty());
    assert(c4[0].text == "VIỆT NAM");

    // 4. Algorithmic fallback for syllable not in dictionary
    auto c5 = engine.lookup("duong");
    bool foundDuong = false;
    for (const auto &c : c5) {
        if (c.text == "đường") {
            foundDuong = true;
            break;
        }
    }
    assert(foundDuong);

    // 5. Partial prefix selection support
    bool foundPartial = false;
    for (const auto &c : c1) {
        if (c.text == "xin" && c.consumedLen == 3) {
            foundPartial = true;
            break;
        }
    }
    assert(foundPartial);

    std::cout << "All VietnamesePinyinEngine tests passed.\n";
    return 0;
}
