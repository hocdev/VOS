# Kho VOS nfscdos cho Debian 13 amd64

## Upload

Giải nén `linux.hocdev.com-nfscdos.zip` ngay trong DocumentRoot của linux.hocdev.com. ZIP đã có thư mục nfscdos. Nếu từng triển khai bản cũ, giữ bản sao lưu ngoài DocumentRoot, giải nén vào thư mục tạm rồi thay cả thư mục nfscdos để tránh trộn hai chỉ mục. Không thay thư mục COS_SoftWareCenter hoặc images_64. Web server cần đọc được file tĩnh, kể cả các file không có đuôi. Bỏ qua quy tắc chuyển hướng CMS cho /nfscdos/. Không cần PHP cho kho này.

Kiểm tra từ máy khách sau khi upload

```sh
curl -fsS https://linux.hocdev.com/nfscdos/dists/3.0/InRelease | head
curl -fsSI https://linux.hocdev.com/nfscdos/dists/3.0/softwarecenter/binary-amd64/Packages.xz
```

## Máy VOS

Gói `vos-appstore_1.0.1-m50+1vos3_amd64.deb` cho VOS có sẵn nguồn APT và khóa công khai. Chạy trong thư mục chứa file này nếu máy đang dùng phiên bản cũ.

```sh
sudo apt install ./vos-appstore_1.0.1-m50+1vos3_amd64.deb
sudo apt update
apt-cache policy 7zip vlc
sudo apt install 7zip
7z i
```

Để dùng kho trên Debian 13 amd64 không có desktop VOS, chỉ cài nguồn APT. Kiểm tra mã băm trước khi tin khóa. Giữ nguồn Debian trixie main và trixie-security main để cung cấp thư viện và bản vá.

```sh
set -eu
key=$(mktemp)
trap 'rm -f "$key"' EXIT
curl -fsS https://linux.hocdev.com/nfscdos/vos-nfscdos.gpg -o "$key"
echo "eb1e9762e716b6865d6ffba89ad64a38aae9d595a7b79e1f735669783c327766  $key" | sha256sum -c -
sudo install -m 0644 "$key" /usr/share/keyrings/vos-nfscdos.gpg
echo 'deb [arch=amd64 signed-by=/usr/share/keyrings/vos-nfscdos.gpg] https://linux.hocdev.com/nfscdos 3.0 softwarecenter' | sudo tee /etc/apt/sources.list.d/cdos-appstore.list
sudo apt update
apt-cache policy 7zip vlc
```

## Bảo trì

Chỉ upload ZIP công khai. Khóa ký RSA 3072 có fingerprint `4CCDD329671CFBC4D4358059F4C9B6843C60CD9E` được tạo trong Debian-12 WSL tại `/root/.gnupg-vos-nfscdos`. Khóa được bảo vệ bằng quyền thư mục root 0700, không có mật khẩu. Sao lưu khóa ở nơi riêng có mã hóa trước khi xóa WSL. Nếu mất khóa phải cập nhật khóa công khai trên máy khách.

Kho là ảnh chụp tại thời điểm tạo. File nfscdos-packages.csv liệt kê nguồn Debian, phiên bản và SHA256. File nfscdos-unmatched.csv liệt kê tên gói không có bản khớp. Tên trùng không đảm bảo phiên bản Debian giống bản NFS hoặc driver phù hợp với thiết bị. Không dùng trusted=yes. Chỉ mục lấy từ Debian main, bản quyền và điều kiện phân phối từng phần mềm nằm trong gói Debian tương ứng. Trước khi phân phối công khai, kiểm tra cả nghĩa vụ cung cấp mã nguồn tương ứng.

Trong WSL, thư mục làm việc là /var/local/vos-apt. Để dựng lại cùng ảnh chụp, chạy tại thư mục dự án với quyền root

```sh
python3 tools/nfscdos/fetch.py
bash tools/nfscdos/index.sh
python3 tools/nfscdos/package.py
```

Các lệnh dùng manifest.json và missing.json của lần tạo trước. Nếu Debian đã thay phiên bản, tạo lại manifest từ chỉ mục mới đã xác thực và dựng pool sạch trước khi ký. Khóa riêng và thư mục làm việc không được đồng bộ lên web.
