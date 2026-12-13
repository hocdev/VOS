# VOS AppStore trên linux.hocdev.com

Gói linux.hocdev.com-nfs-api.zip gồm 33 thư mục endpoint có index.php, mã PHP dùng chung, ServerConfig.ini và hai .htaccess thay thế cấu hình rewrite cũ. Yêu cầu PHP 8.1 trở lên bản 64 bit, PDO SQLite và Apache dùng DirectoryIndex index.php. Không cần mod_rewrite. Giữ nguyên các database, kho tar.gz, images_64 và nfscdos hiện có.

## Cập nhật bản cũ

Chọn một trong hai cách. Thư mục gốc website là nơi chứa COS_SoftWareCenter, images_64 và nfscdos.

### Dùng SSH

Đặt ZIP và install-vos-api.sh ngoài thư mục web. Đứng trong thư mục gốc website, chạy lệnh dưới đây với đường dẫn thực tế. Cần bash và unzip. Script lưu bản cũ trong thư mục riêng tại /var/tmp và in vị trí sao lưu trước khi cài.

```sh
bash ~/install-vos-api.sh ~/linux.hocdev.com-nfs-api.zip
```

### Dùng trình quản lý file

Di chuyển bốn **file** sau ra thư mục sao lưu ngoài website. Nếu đã là thư mục thì giữ nguyên. Sao lưu cả api.php, ServerConfig.ini và hai .htaccess cũ nếu đã tùy chỉnh.

```text
COS_SoftWareCenter/software/checkNet
COS_SoftWareCenter/software/advertise/queryAllList
COS_SoftWareCenter/db/1710238809060/cdos
COS_SoftWareCenter/backupImg/1710238809060/cdos
```

Giải nén ZIP vào thư mục gốc website. Chọn gộp thư mục và ghi đè file, kể cả .htaccess. Không thay toàn bộ COS_SoftWareCenter. Hai thư mục cdos mới dùng lại db/softcenterdbs.tar.gz và backupImg/images.tar.gz. Không xóa hai file tar.gz đó.

## Hỗ trợ URL cũ không có dấu / cuối

Gọi trực tiếp index.php hoặc URL có dấu / cuối không cần rewrite. Với URL thiếu dấu /, Apache thường chuyển hướng 301. Một số phần mềm không theo chuyển hướng hoặc chuyển POST thành GET. Để ứng dụng cũ giữ đúng phương thức và dữ liệu, dùng vos-appstore-aliases.conf đã thử với Apache 2.4 và mod_alias.

1. Trong file cấu hình, thay toàn bộ /var/www/linux.hocdev.com bằng DocumentRoot thực tế, không có dấu / cuối.
2. Đặt file ở /etc/apache2/vos-appstore-aliases.conf ngoài thư mục web. Trong VirtualHost HTTPS của riêng linux.hocdev.com, trước các Alias tổng quát, thêm dòng sau.

```apache
Include /etc/apache2/vos-appstore-aliases.conf
```

3. Nếu chưa có thư mục trạng thái, tạo nó với tài khoản chạy PHP thực tế. Ví dụ dưới đây dùng www-data trên Ubuntu. Sau đó kiểm tra và nạp lại Apache.

```sh
sudo install -d -m 0700 -o www-data -g www-data /var/lib/nfs-appstore
sudo apache2ctl configtest && sudo systemctl reload apache2
```

Không đặt state.sqlite trong thư mục web. Nếu dùng hosting không có quyền chỉnh VirtualHost, gửi cấu hình AliasMatch cho nhà cung cấp hoặc dùng URL kết thúc bằng /index.php từ client. Bình luận và phản hồi cần thư mục trạng thái riêng. Tài khoản đám mây NFS và lịch sử cài đặt cá nhân vẫn trả 501. Không tự động đồng bộ được phiên bản kho khác 1710238809060 nếu chưa tạo thư mục phiên bản tương ứng.

## Kiểm tra

```sh
base=https://linux.hocdev.com/COS_SoftWareCenter
curl -fsS "$base/software/checkNet/index.php"
curl -fsS "$base/software/advertise/queryAllList/index.php"
curl -fsS "$base/software/searchSoftware/index.php?keyword=vlc"
curl -sS -o /dev/null -w '%{http_code}\n' "$base/software/searchSoftware?keyword=vlc"
```

Lệnh cuối phải trả 200 trực tiếp khi AliasMatch hoạt động. Nếu trả 301, kiểm tra VirtualHost và đường dẫn AliasMatch. Nếu nhận 500, kiểm tra nhật ký PHP, PDO SQLite và quyền đọc database.

## Đóng gói lại

Chạy python3 tools/nfs-api/package.py --api-only từ thư mục dự án. Thêm đường dẫn vào endpoints.txt khi bổ sung endpoint. Chạy test.py chỉ trên Apache thử nghiệm cục bộ với dữ liệu riêng vì kiểm thử có ghi dữ liệu. Tham số --index và --slash dùng cổng 18622, --aliases dùng cổng 18623.
