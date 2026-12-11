# Phục dựng GmSSL cho VOS Browser

ISO `NFSDesktop-5.0-G240-251209-amd64.iso` chứa NFS Browser
`6.0.1-m3+16nfs5` trên Chromium `105.0.5160.0`. Kho công khai
`nfschina/nfs-browser` dùng Chromium `55.0.2883.75`.

## Những gì quan sát được trong ISO

| Thành phần | Vị trí và giao diện quan sát được | Phần cần phục dựng |
| --- | --- | --- |
| TLCP | Binary `nfs-browser` chứa `GmsslHost::NFS_Brower_OpenTLCPClient` và `GmsslHost::NFS_Brower_CloseTLCPClient`. `gmssl_config` chứa danh sách tên miền. | Điều kiện chọn TLCP, định dạng thông điệp và hành vi của tiến trình mạng. Cần kiểm thử hai chứng thư, chuỗi tin cậy và tên máy chủ trong trình duyệt. |
| SKF | `resources.pak` mục 17480 chứa `getGmsslSkfList`, `importSkf` và `removeSkf(index)`. Cơ sở SQLite `Gmssl` có bảng `gmssl_skf(path)`. | Quyền nạp thư viện, quản lý thiết bị/PIN và ABI của driver Linux thực tế. |
| Chứng thư | Mục 17480 gọi `getGmsslCertificateList`. SQLite có bảng `gmssl_cert` với khóa `fingerprint256` và bảng `gmssl_auth` với hai cột `sid`, `pin`. | Quy tắc nhập và xóa chứng thư, cách lưu thông tin xác thực và quyền truy cập. |
| Cài đặt | Mục 17481 gắn công tắc vào `support_gmssl.enabled` và gọi `GetNfsLicenseStatus`. | Xác định điều kiện bật tương ứng với phản hồi gốc. |
| WebCrypto | Binary có dấu vết khởi tạo cho `SM2`, `SM2_ECB`, `SM2_SIGN`, `SM3` và `SM4_CBC`. | Xác minh tên thuật toán qua JavaScript, tham số, định dạng khóa và thao tác cho từng thuật toán. |

## Patch thử nghiệm

`chromium-105-gmssl-sm3.patch` nối thao tác băm `SM3` từ Blink đến hàm
`sm3_digest` của GmSSL. API thử nghiệm là
`crypto.subtle.digest("SM3", data)`. Patch giữ nguyên ID các thuật toán có
sẵn và chỉ biên dịch mô-đun SM3 vào đích WebCrypto. Patch có ca kiểm thử cho
`abc` và đầu vào rỗng.

Trong checkout Chromium đầy đủ ở commit
`86e3b2265a746d90ce9333eaadf697d90205a106`, sau khi đồng bộ phụ thuộc bằng
`gclient`, chuẩn bị và áp dụng patch trên Linux như sau. Đặt
`VOS_RECOVERY` thành đường dẫn tuyệt đối tới thư mục này.

```sh
git clone https://github.com/guanzhi/GmSSL.git third_party/gmssl/src
git -C third_party/gmssl/src checkout --detach f48e05164fe275d6b596e1248627871491ddcbbd
git apply --check "$VOS_RECOVERY/chromium-105-gmssl-sm3.patch"
git apply "$VOS_RECOVERY/chromium-105-gmssl-sm3.patch"
git apply "$VOS_RECOVERY/chromium-105-vos-branding.patch"
cp -a "$VOS_RECOVERY/branding-assets/chrome/." chrome/
gn gen out/vos-recovery --args='is_debug=false target_cpu="x64"'
autoninja -C out/vos-recovery chrome components_unittests
out/vos-recovery/components_unittests --gtest_filter=WebCryptoShaTest.*
```

Các lệnh trên dành cho bản thử nghiệm Chromium với nhận diện VOS và SM3.
Các icon PNG là tài nguyên đầu vào của GRIT. Script
`build-chromium105-source.sh` đồng bộ source, chạy hook và build cùng cấu
hình thử nghiệm từ thư mục Linux có `depot_tools` trên PATH và các gói
phụ thuộc Chromium đã được cài đặt.

Script cũng áp dụng `chromium-105-gmssl-sm4-cbc.patch` sau patch SM3.
Patch thử nghiệm đăng ký tên `SM4_CBC` với Blink và nối WebCrypto với
thư viện GmSSL được biên dịch trong cùng quy trình. Phạm vi hiện tại gồm
tạo khóa 128 bit, nhập/xuất khóa `raw`, mã hóa và giải mã CBC với IV
16 byte. Cần xác minh giao diện JavaScript và định dạng khóa với bản NFS.
TLCP, SKF và WebCrypto SM2 còn cần phần tích hợp Chromium. Source
`welcome.js` chứa bản sửa bảy màn, còn cây GRIT và đường dẫn WebUI
tương ứng của NFS chưa được phục dựng trong checkout Chromium.
Các tài nguyên WebUI NFS còn phụ thuộc vào mã xử lý native của NFS. Việc
kiểm tra các tài nguyên chỉ áp dụng cho đúng binary đi kèm chúng, vì mỗi
bản build có thể tạo bộ ID GRIT khác nhau.

## Kết quả kiểm thử

- SM3 qua đích GN độc lập khớp ba vector `abc`, đầu vào rỗng và đầu vào
  đủ một khối 64 byte. Mã SM3 cũng biên dịch cho Linux amd64.
- GmSSL 3.1.0 truyền dữ liệu khứ hồi qua TLCP trên loopback với hai chứng
  thư ký và mã hóa. Máy khách từ chối chuỗi chứng thư khi dùng CA khác.
- GN dừng ở bước tạo cấu hình build Chromium vì cây source hiện có thiếu
  tệp gốc `.gn`. Ca kiểm thử WebCrypto trong Chromium và tương thích thiết
  bị SKF còn chờ xác minh.

Danh sách gói của ISO vẫn yêu cầu `vos-browser`. Hiện bước build gói VOS
không tạo `.deb` cho trình duyệt. Để tạo ISO có trình duyệt, cần cung cấp
gói `vos-browser` từ quy trình build và đóng gói riêng.

## Kiểm tra bổ sung SM2, SM4, TLCP và SKF

`gmssl-3.1.0-sm4-padding.patch` sửa hàm giải mã CBC trong checkout GmSSL
đã ghim ở trên. Hàm kiểm tra tất cả byte padding trước khi ghi bản rõ
vào vùng đệm đầu ra. Sau khi áp dụng patch và build lại GmSSL trên Linux,
có thể biên dịch ca kiểm thử độc lập bằng lệnh sau. Đặt `GMSSL_SRC` và
`GMSSL_BUILD` thành đường dẫn tuyệt đối tới source và thư mục build.

```sh
cc -I"$GMSSL_SRC/include" "$VOS_RECOVERY/test_gmssl_sm2_sm4.c" \
  "$GMSSL_BUILD/bin/libgmssl.a" -ldl -o test-gmssl-sm2-sm4
./test-gmssl-sm2-sm4
```

Ca kiểm thử đã chạy trên Windows và đã được biên dịch chéo cho Linux amd64.
Nó kiểm tra SM4-CBC khứ hồi, từ chối padding sai mà không ghi ra đầu ra,
và SM2 ký/xác minh với khóa công khai, kể cả khi thông điệp bị đổi.
Định dạng chữ ký và tham số JavaScript của NFS cần đối chiếu trên browser.

Máy khách TLCP thử nghiệm của GmSSL kết nối tới `127.0.0.1` dù chứng thư ký
có SAN DNS `localhost`. Tích hợp Chromium cần xác minh danh tính máy chủ và
chuỗi chứng thư trước khi chấp nhận kết nối. Với SKF, thư viện Linux biên
dịch chéo có bộ nạp driver, nhưng môi trường hiện tại chưa xác minh được
ABI của driver trên USB token.
