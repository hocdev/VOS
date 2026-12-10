cmake_minimum_required(VERSION 3.16)
project(fcitx5-vietnamese VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Fcitx5Core 5.1.0 REQUIRED)
include(GNUInstallDirs)

option(ENABLE_TEST "Build unit tests" OFF)

add_fcitx5_addon(vietnamese
    src/telex_engine.cpp
    src/vietnamese_engine.cpp
    src/vietnamese_addon.cpp
)
target_include_directories(vietnamese PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(vietnamese Fcitx5::Core Fcitx5::Config)

install(TARGETS vietnamese DESTINATION "${CMAKE_INSTALL_LIBDIR}/fcitx5")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/vietnamese-addon.conf.in"
    "${CMAKE_CURRENT_BINARY_DIR}/vietnamese-addon.conf"
    @ONLY
)
install(
    FILES "${CMAKE_CURRENT_BINARY_DIR}/vietnamese-addon.conf"
    RENAME vietnamese.conf
    DESTINATION "${FCITX_INSTALL_PKGDATADIR}/addon"
)
install(
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/vietnamese.conf"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx5/inputmethod"
)
install(
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/data/vi_pinyin.dict"
    DESTINATION "${FCITX_INSTALL_PKGDATADIR}/vietnamese"
)

if (ENABLE_TEST)
    enable_testing()
    add_executable(test_vietnamese_engine
        src/telex_engine.cpp
        src/vietnamese_engine.cpp
        test/test_vietnamese_engine.cpp
    )
    target_include_directories(test_vietnamese_engine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    add_test(NAME test_vietnamese_engine COMMAND test_vietnamese_engine)
endif()
