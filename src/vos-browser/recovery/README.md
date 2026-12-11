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

## Nền Chromium Stable 159

Script `build-chromium159-source.sh` ghim Chromium `159.0.8154.58`
(`dddaafb376caed960222ec039fe068737c3bb2db`) và GmSSL 3.1.0. Trên
Linux có `depot_tools` và các phụ thuộc Chromium, chạy từ workspace VOS:

```sh
bash src/vos-browser/recovery/build-chromium159-source.sh /path/to/linux/build
```

Script đồng bộ source, build GmSSL, chạy ca kiểm thử thư viện SM2/SM4,
rồi áp dụng các patch branding và WebCrypto của Chromium 159 trước
khi chạy GN/Ninja. Các icon PNG là tài nguyên đầu vào của GRIT. Patch
WebCrypto đăng ký `SM3` cho thao tác digest và `SM4_CBC` cho tạo khóa
128 bit, nhập/xuất khóa raw, mã hóa và giải mã CBC với IV 16 byte.
Các patch mang số 105 được giữ làm tham chiếu phục dựng.

Patch `chromium-159-vos-intro.patch` đưa bảy màn tiếng Việt và tiếng Anh
vào thành phần intro của Chromium 159. Nút Get Started dùng lại luồng
tiếp tục của Chromium. Phiên bản này dùng nội dung HTML và CSS. Source
`welcome.js` giữ bản sửa Lottie cũ để tham chiếu trong quá trình chuyển
hoạt ảnh. Patch thử nghiệm `chromium-159-gmssl-sm2-sign.patch` thêm
`SM2_SIGN` với khóa tạo trong trình duyệt, chữ ký DER và định danh mặc
định của GmSSL. Cần đối chiếu API này với NFS và chạy kiểm thử Chromium.
TLCP và SKF còn thiếu mã tích hợp trong Chromium 159. Gói ISO chờ bản
trình duyệt mới được biên dịch và kiểm chứng từ source.

## Kết quả kiểm thử

- SM3 qua đích GN độc lập khớp ba vector `abc`, đầu vào rỗng và đầu vào
  đủ một khối 64 byte. Mã SM3 cũng biên dịch cho Linux amd64.
- GmSSL 3.1.0 truyền dữ liệu khứ hồi qua TLCP trên loopback với hai chứng
  thư ký và mã hóa. Máy khách từ chối chuỗi chứng thư khi dùng CA khác.
- Trong lần thử trên Chromium 105, GN dừng vì checkout thử nghiệm thiếu
  tệp gốc `.gn`. Ca kiểm thử WebCrypto trong Chromium và tương thích thiết
  bị SKF còn chờ xác minh.

Workflow `Build VOS ISO` chạy job build Chromium trước, rồi chuyển
`vos-browser_159.0.8154.58+vos1_amd64.deb` từ cùng lần chạy sang job ISO.
Job ISO kiểm tra phiên bản đã cài trong danh sách gói của hệ thống live.
Job Chromium có thể dùng runner Linux x64 dung lượng lớn qua biến
repository `VOS_CHROMIUM_RUNNER` khi runner mặc định thiếu tài nguyên.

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
