#!/usr/bin/env bash
set -euo pipefail

recovery=$(cd "$(dirname "$0")" && pwd)
build_root=${1:?Đường dẫn tuyệt đối tới thư mục build trên Linux}
chromium=dddaafb376caed960222ec039fe068737c3bb2db  # 159.0.8154.58
gmssl=f48e05164fe275d6b596e1248627871491ddcbbd

mkdir -p "$build_root"
cd "$build_root"
if [[ ! -f .gclient ]]; then
    gclient config --unmanaged https://chromium.googlesource.com/chromium/src.git
fi
gclient sync --revision "src@$chromium" --nohooks --no-history
cd src
test "$(git rev-parse HEAD)" = "$chromium"
if [[ "${VOS_INSTALL_BUILD_DEPS:-0}" == 1 ]]; then
    bash build/install-build-deps.sh --no-prompt --no-arm --no-chromeos-fonts
fi
gclient runhooks

if [[ ! -d third_party/gmssl/src/.git ]]; then
    git clone https://github.com/guanzhi/GmSSL.git third_party/gmssl/src
fi
git -C third_party/gmssl/src checkout --detach "$gmssl"
gmssl_source="$PWD/third_party/gmssl/src"
gmssl_build="$PWD/out/vos-gmssl"
gmssl_patch="$recovery/gmssl-3.1.0-sm4-padding.patch"
if ! git -C "$gmssl_source" apply --reverse --check "$gmssl_patch" 2>/dev/null; then
    git -C "$gmssl_source" apply "$gmssl_patch"
fi
cmake -S "$gmssl_source" -B "$gmssl_build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF
cmake --build "$gmssl_build" --target gmssl
cc -I"$gmssl_source/include" "$recovery/test_gmssl_sm2_sm4.c" \
    "$gmssl_build/bin/libgmssl.a" -ldl -o "$gmssl_build/test-gmssl-sm2-sm4"
"$gmssl_build/test-gmssl-sm2-sm4"

patches=("$recovery/chromium-159-vos-branding.patch"
         "$recovery/chromium-159-gmssl-webcrypto.patch"
         "$recovery/chromium-159-gmssl-sm2-sign.patch"
         "$recovery/chromium-159-vos-intro.patch")
for patch in "${patches[@]}"; do
    if ! git apply --reverse --check "$patch" 2>/dev/null; then
        git apply "$patch"
    fi
done
cp -a "$recovery/branding-assets/chrome/." chrome/

gn gen out/vos-recovery --args='target_os="linux" target_cpu="x64" is_debug=false is_component_build=false symbol_level=0 blink_symbol_level=0 v8_symbol_level=0'
autoninja -C out/vos-recovery chrome chrome_sandbox components_unittests
out/vos-recovery/components_unittests \
    --gtest_filter='WebCryptoShaTest.*:WebCryptoSm2SignTest.*'
