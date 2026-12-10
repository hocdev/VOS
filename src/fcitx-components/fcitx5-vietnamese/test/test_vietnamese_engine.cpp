/*
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "telex_engine.h"
#include "vietnamese_engine.h"

#include <cassert>
#include <iostream>
#include <string>

static std::string typeWord(vos::vietnamese::VietnameseTelexEngine &eng,
                            const std::string &keys) {
    eng.reset();
    for (char c : keys) {
        eng.processChar(c);
    }
    return eng.commit();
}

int main() {
    // === 1. Telex tests (default mode) ===
    vos::vietnamese::VietnameseTelexEngine telex;
    assert(typeWord(telex, "Tieesng") == "Tiếng");
    assert(typeWord(telex, "Vieetj") == "Việt");
    assert(typeWord(telex, "VIETEJ") == "VIỆT");
    assert(typeWord(telex, "nguowif") == "người");
    assert(typeWord(telex, "dduowcj") == "được");
    assert(typeWord(telex, "truowngf") == "trường");
    assert(typeWord(telex, "hoaf") == "hoà");
    assert(typeWord(telex, "toasn") == "toán");
    assert(typeWord(telex, "quas") == "quá");
    assert(typeWord(telex, "gias") == "giá");
    assert(typeWord(telex, "gif") == "gì");
    assert(typeWord(telex, "aaa") == "aa");
    assert(typeWord(telex, "ddd") == "dd");
    assert(typeWord(telex, "ass") == "as");
    assert(typeWord(telex, "ww") == "w");
    assert(typeWord(telex, "window") == "window");
    assert(typeWord(telex, "focus") == "focus");
    assert(typeWord(telex, "browser") == "browser");

    // === 2. VNI tests ===
    vos::vietnamese::TelexOptions vniOpts;
    vniOpts.mode = vos::vietnamese::DirectMode::VNI;
    vos::vietnamese::VietnameseTelexEngine vni(vniOpts);
    assert(typeWord(vni, "Tie6ng1") == "Tiếng");
    assert(typeWord(vni, "Vie6t5") == "Việt");
    assert(typeWord(vni, "d9u7o7c5") == "được");
    assert(typeWord(vni, "ngu7o7i2") == "người");

    // === 3. Bính âm (candidate mode) tests ===
    vos::vietnamese::VietnamesePinyinEngine binhAm;
    binhAm.loadDictionaryFromString(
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

    auto c1 = binhAm.lookup("xinchao");
    assert(!c1.empty() && c1[0].text == "xin chào");

    auto c2 = binhAm.lookup("toilanguoivietnam");
    assert(!c2.empty() && c2[0].text == "tôi là người Việt Nam");

    auto c3 = binhAm.lookup("VIETNAM");
    assert(!c3.empty() && c3[0].text == "VIỆT NAM");

    std::cout << "All Telex, VNI, and Binh Am tests passed.\n";
    return 0;
}
