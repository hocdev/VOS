# Triển khai API VOS App Store trên linux.hocdev.com

## Bản sửa lỗi 404

Giải nén `linux.hocdev.com-nfs-api.zip` vào đúng thư mục đang chứa `COS_SoftWareCenter`, `images_64` và `nfscdos`. Chọn gộp thư mục và ghi đè 6 file trong ZIP. Đừng xóa thư mục dữ liệu hoặc thêm một cấp thư mục mang tên ZIP.

Hai URL dưới đây có file JSON không đuôi ngay tại đường dẫn ứng dụng gọi. Không đổi tên hoặc thêm đuôi .json. Khi cập nhật danh sách quảng cáo, chạy lại trình đóng gói với ZIP dữ liệu mới để tạo lại danh sách tĩnh.

- [checkNet](https://linux.hocdev.com/COS_SoftWareCenter/software/checkNet) phải trả HTTP 200 với `"result":true`.
- [Quảng cáo](https://linux.hocdev.com/COS_SoftWareCenter/software/advertise/queryAllList) phải trả HTTP 200 với 5 mục trong `result` ở bản hiện tại.
- [Kiểm tra PHP](https://linux.hocdev.com/COS_SoftWareCenter/api.php) phải trả tên dịch vụ VOS App Store. Nếu hai URL đầu hoạt động nhưng URL này lỗi, kiểm tra cấu hình PHP và DocumentRoot trước khi dùng các API động.

Nếu URL vẫn trả 404, kiểm tra vị trí của `COS_SoftWareCenter/software/checkNet` ngay bên cạnh thư mục `COS_SoftWareCenter/db` trong cùng website. Xóa cache 404 nếu website có proxy lưu đệm. Nếu máy chủ chuyển mọi yêu cầu kể cả file có thật sang CMS hoặc PHP-FPM, cần cấu hình máy chủ để phục vụ trực tiếp hai file trên.

## Chọn một gói

- Dùng `linux.hocdev.com-nfs-api.zip` nếu đã có ba file SQLite trong `COS_SoftWareCenter/db/`, hai kho tar.gz và thư mục `images_64/`.
- Dùng `linux.hocdev.com-nfs-full.zip` để cài mới. Gói này chứa dữ liệu và API, không chứa kho gói Debian.

Giải nén vào DocumentRoot của tên miền. Sao lưu trước nếu hai thư mục đích đã có quy tắc Apache riêng. Giữ cả hai file ẩn `.htaccess`. Thư mục gốc của website không bị thay đổi cấu hình. Nếu website có quy tắc chuyển mọi URL sang CMS, loại trừ các đường dẫn sau trước quy tắc CMS trong .htaccess gốc.

```apache
RewriteRule ^(?:COS_SoftWareCenter|softcenter-conf-server|images_64)/ - [L]
```

## Apache trên Ubuntu

Cần Apache 2.4, mod_rewrite, PHP 8.1 trở lên bản 64 bit với PDO SQLite. Tên người dùng chạy PHP trong ví dụ là www-data. Nếu dùng PHP-FPM, thay bằng tài khoản của pool tương ứng. Giữ cấu hình PHP hiện có.

```sh
sudo apt-get install php-sqlite3
sudo a2enmod rewrite
sudo install -d -o www-data -g www-data -m 0700 /var/lib/nfs-appstore
```

Trong VirtualHost HTTPS, cho phép `AllowOverride FileInfo` và `Options +FollowSymLinks` trong hai thư mục bên dưới. Thay đường dẫn mẫu bằng DocumentRoot thật. Nếu đã cho phép AllowOverride All thì giữ nguyên.

```apache
<Directory "/var/www/linux.hocdev.com/COS_SoftWareCenter">
    Options +FollowSymLinks -Indexes
    AllowOverride FileInfo
    LimitRequestBody 65536
</Directory>
<Directory "/var/www/linux.hocdev.com/softcenter-conf-server">
    Options +FollowSymLinks -Indexes
    AllowOverride FileInfo
</Directory>
```

Chạy `sudo apache2ctl configtest && sudo systemctl reload apache2`. Nếu dùng PHP-FPM, bật SQLite trong đúng phiên bản PHP của website và nạp lại pool. Không cấp quyền ghi cho PHP vào mã nguồn hoặc thư mục ảnh. Chỉ cho ghi vào thư mục trạng thái riêng ngoài web. Có thể đặt biến môi trường NFS_STATE_DIR để đổi đường dẫn mặc định. Nếu không có thư mục này, chức năng ghi và đọc bình luận trả 503, danh mục vẫn hoạt động.

## Kiểm tra sau khi triển khai

```sh
base=https://linux.hocdev.com
curl -fsS "$base/softcenter-conf-server/getServerConfig"
curl -fsS "$base/COS_SoftWareCenter/software/checkNet"
curl -fsS "$base/COS_SoftWareCenter/software/searchSoftware?keyword=vlc&pageSize=1"
curl -fsS "$base/COS_SoftWareCenter/software/comment/getCommentsBySoftwareId?softwareId=1481945328251830273"
curl -fsSI "$base/COS_SoftWareCenter/db/1710238809060/cdos"
curl -fsSI "$base/COS_SoftWareCenter/backupImg/1710238809060/cdos"
```

Kiểm tra JSON có success bằng true, tìm được VLC và hai gói dữ liệu trả HTTP 200. Nếu nhận mã nguồn PHP, lập tức gỡ file API khỏi web và cấu hình trình chạy PHP. Nếu trả 404, kiểm tra file ẩn, mod_rewrite, AllowOverride và quy tắc CMS. Nếu trả 500, xem error log của VirtualHost và kiểm tra PDO SQLite.

## Vận hành

Trạng thái nằm trong `/var/lib/nfs-appstore/state.sqlite`. Sao lưu bằng SQLite trước khi chuyển máy chủ. Bình luận ẩn danh mặc định chờ duyệt. Chỉ duyệt sau khi xem nội dung. Phản hồi có thể chứa thông tin liên hệ, chỉ quản trị viên được xem. Không công khai file trạng thái. Cân nhắc tắt ghi query string trong access log cho yêu cầu đồng bộ có mã thiết bị.

```sh
sudo sqlite3 -readonly /var/lib/nfs-appstore/state.sqlite 'SELECT id,softwareId,content FROM comments WHERE approved=0;'
sudo sqlite3 -readonly /var/lib/nfs-appstore/state.sqlite 'SELECT id,body,created FROM feedback ORDER BY id DESC LIMIT 20;'
```

Để duyệt, thay 123 bằng ID đã kiểm tra trong lệnh sau.

```sh
sudo -u www-data sqlite3 /var/lib/nfs-appstore/state.sqlite 'UPDATE comments SET approved=1 WHERE id=123;'
```

API dùng danh mục x86_64 từ ISO. Chưa tích hợp tài khoản đám mây NFS và lịch sử cài đặt cá nhân, hai API này trả 501. Nhật ký phiên bản để trống. API không lưu địa chỉ MAC. Các yêu cầu ghi cần POST, giới hạn 30 lần mỗi phút theo địa chỉ máy khách. Chưa xác minh mọi thao tác trên desktop thật. Đồng bộ trả lại bản dữ liệu đóng gói, không tự lấy bản mới từ NFS. Khi thay dữ liệu phải cập nhật REV, các kho nén và bản SQLite cùng lúc.

Kho APT ký số cùng các file .deb là dịch vụ riêng. Cần cung cấp chỉ mục và các gói tương thích VOS cho những ứng dụng chưa có trong nguồn Debian. Không bật trusted=yes. Gói client hiện chỉ đi kèm mẫu cdos-appstore.list trong /usr/share/cdos-appstore, chưa kích hoạt nguồn /nfscdos trong /etc/apt/sources.list.d/.

## Tạo lại gói và kiểm thử

Chạy `python3 tools/nfs-api/package.py` với Python 3.11 trở lên tại thư mục VOS, giữ file ZIP dữ liệu cũ trong build. Chạy `python3 tools/nfs-api/test.py` với Apache thử nghiệm tại 127.0.0.1 cổng 18622, DocumentRoot là bản giải nén đầy đủ và NFS_STATE_DIR trỏ đến thư mục thử nghiệm trống. Bộ kiểm thử có tạo bình luận và phản hồi mẫu.
