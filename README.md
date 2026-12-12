# VOS

ISO **VOS** (amd64) hỗ trợ chạy Live và cài đặt. VOS dùng nền Debian 13 Trixie và môi trường desktop **Found Desktop (CDOS)**.

## Thành phần chính

- **Desktop Shell & Taskbar (`src/`)**: `found-desktop`, `found-desktop-common`, `found-desktop-environment` (`cdos-desktop`, mã nguồn phục dựng taskbar `src/taskbar/`, applets thanh tác vụ `menu@cdos.org`, `window-list@cdos.org`, `systray@cdos.org`, `sound@cdos.org`, `network@cdos.org`, `calendar@cdos.org`, `notifications@cdos.org`, `show-desktop@cdos.org`)
- **Window Manager & Session**: `mutter` (3.36), `mutter-common`, `libmutter-6-0`, `gir1.2-mutter-6`, `found-session`, `found-session-common` (`cdos-session`, `cdos-xorg.desktop`)
- **Settings & Control Center**: `found-settings-daemon`, `found-control-center`, `found-control-center-data`, `found-gsettings-schemas`, `found-tools`, `found-ui-scaling`, `found-livecd-customization`
- **File Manager & Desktop Icons**: `nemo`, `nemo-data`, `libnemo-extension1`, `gir1.2-nemo-3.0`, `nemo-print` (`nemo-desktop`)
- **Themes, Icons, Backgrounds, Boot Splash & Branding**: `found-themes`, `found-icon-theme`, `found-icon-theme-dark`, `found-backgrounds`, `cdos-plymouth-theme-voslogo`, `vos-custom-jjw`, cùng ảnh nền, logo và watermark VOS.
- **Tương thích Bullseye và Bookworm**: `vos-compat-libs` bổ sung các thư viện SONAME cũ (`libcroco-0.6.so.3`, `libgnome-desktop-3.so.19`, `libtracker-sparql-2.0.so.0` + `tracker-2.0`, `libwacom.so.2`, `libbfd-2.35.2-system.so`, `libicudata/icui18n/icuuc.so.67`, `libgeocode-glib.so.0`, `libsm_devctl.so.1`) để chạy các thành phần VOS trên Bookworm.

## Cấu trúc thư mục

- [repo/pool/main/](repo/pool/main/): Các gói `.deb` cục bộ bổ sung cho ISO.
- [src/](src/): Cây gói `.deb` và mã C phục dựng. Build tích hợp hàm lấy thư mục launcher vào `cdos-desktop` và hai hàm kiểm tra môi trường vào `libfound-desktop-4`. Các phần còn lại của hai thư viện vẫn cần binary Found hiện có để cung cấp đủ ABI. Found Control Center và search provider được build từ C dựa trên [FoundUI 3.38.4](https://gitee.com/src-anolis-foundui/found-control-center/tree/22a37415013839c4eaf32061dcb70069277821b9). Bản build dùng archive nguồn đã ghim SHA-256 và bổ sung hai panel `remote` và `display-mate`.
- Mã C của các helper lấy từ [GNOME Control Center 3.38.5](https://download.gnome.org/sources/gnome-control-center/3.38/), [GNOME Session 3.22.2](https://download.gnome.org/sources/gnome-session/3.22/) và [Mutter 3.36.9](https://download.gnome.org/sources/mutter/3.36/). Giấy phép chung của các mã nguồn này nằm trong [COPYING](COPYING). `mem-usage` được phục dựng theo hành vi của bản Found.
- Mã C cho các plugin accessibility, automount, clipboard, thông báo in, screensaver proxy, sound và helper X11 của Settings Daemon dựa trên mã Cinnamon Settings Daemon, có điều chỉnh ABI, schema và hành vi theo bản Found. `csd-tlp-helper` được phục dựng theo cấu hình và cách gọi TLP của bản Found.
- `cdos-settings-daemon` dựa trên [Cinnamon Settings Daemon 2.4.3](https://github.com/linuxmint/cinnamon-settings-daemon/tree/2.4.3) và `libcsd.so` dùng mã nền [Cinnamon Settings Daemon 2.8.4](https://github.com/linuxmint/cinnamon-settings-daemon/tree/2.8.4) cùng các API phục dựng của Found. Cả hai được biên dịch khi đóng gói. Trên Debian hoặc WSL, build Settings Daemon cần thêm `libcups2-dev`, `libdbus-glib-1-dev`, `libgeoclue-2-dev`, `libgeocode-glib-dev`, `libgnomekbd-dev`, `libgudev-1.0-dev`, `libnotify-dev`, `libpolkit-gobject-1-dev`, `libpulse-dev`, `libsystemd-dev`, `libupower-glib-dev`, `libxcb-randr0-dev`, `libxklavier-dev` và `libxkbregistry0` bên cạnh GCC, Make, GTK 3 và pkg-config.
- `found-screen-color` dùng bảng gamma từ [Redshift 1.12](https://github.com/sharpbracket/redshift/tree/v1.12) theo giấy phép [GPL-3.0-or-later](COPYING.GPL-3.0).
- [tools/vos-exporter/](tools/vos-exporter/): Công cụ Rust + Python hỗ trợ đóng gói và trích xuất tài nguyên hệ thống.
- [live-build/](live-build/): Cấu hình `live-build` (`trixie`, `amd64`, LightDM mặc định phiên `cdos-xorg`, trình cài đặt VOS và kiểm tra liên kết động).
- [.github/workflows/build-iso.yml](.github/workflows/build-iso.yml): Workflow GitHub Actions tự động build ISO trong container `debian:trixie` và tải artifact chứa `vos-desktop-amd64.iso`.

## Build bằng GitHub Actions

VOS Browser được build riêng trong repository `vos-browser`. Workflow ISO
tải gói `.deb` và xác minh SHA-256 từ release có tag khớp
[`live-build/vos-browser.version`](live-build/vos-browser.version). Các lần
build lại ISO dùng cùng release và không biên dịch Chromium.

Mặc định workflow đọc repository `<chủ sở hữu VOS>/vos-browser`. Đặt biến
`VOS_BROWSER_REPOSITORY` nếu dùng repository khác. Với repository riêng
tư, đặt secret `VOS_BROWSER_TOKEN` có quyền đọc release của repository đó.
Release trình duyệt cần có trước lần chạy ISO đầu tiên.

1. Khởi tạo git (nếu chưa có), commit toàn bộ repository và push lên GitHub (`main`).
2. Vào tab **Actions** trên GitHub để theo dõi workflow **Build VOS ISO**. Khi chạy qua **Run workflow**, có thể nhập `release_tag` để tạo GitHub Release kèm tệp `.iso` và `.sha256`.
3. Tải artifact `vos-desktop-amd64-iso` sau khi build hoàn tất.

## Cập nhật hệ thống

`apt update` tải danh mục từ `trixie`, `trixie-updates` và `trixie-security`. ISO dùng metapackage kernel `linux-image-amd64` của Debian và bảo vệ các gói VOS có cùng tên với gói Debian bằng APT pinning.

Có thể đặt `INCLUDE_VOS_BROWSER=0` khi chạy `bash live-build/build.sh` trên WSL Debian 13 để tạo `out/vos-desktop-amd64-no-browser.iso` cho kiểm thử VirtualBox. Build trực tiếp mặc định yêu cầu gói trình duyệt đã xác minh. Trong GitHub Actions, đặt biến repository `INCLUDE_VOS_BROWSER=1` để bật trình duyệt.

## Nâng cấp từ VOS Bookworm

Đường nâng cấp tại chỗ cần bộ gói VOS được build cho Trixie, kể cả các gói có cùng số phiên bản. Trên VM thử nghiệm, cần bỏ nguồn và pin Trixie chỉ dành cho kernel của bản cũ, chuyển APT sang các suite Trixie và cài lại bộ gói VOS cùng lần nâng cấp. Gói `desktop-base` của bản cũ được giữ để bảo vệ giao diện. Khi nâng gói này, cần áp dụng lại hình nền và chủ đề khởi động của VOS.

Với cài đặt UEFI dùng đường dẫn dự phòng `EFI/BOOT/BOOTX64.EFI`, gói `vos-installer` cập nhật shim và GRUB đã ký, sau đó chạy `update-grub`. Phân vùng EFI phải được gắn tại `/boot/efi`. Gói chỉ làm mới đường dẫn dự phòng khi cấu hình GRUB tại đó trỏ tới hệ thống VOS đang nâng cấp. Các lần cập nhật gói shim hoặc GRUB đã ký cũng kích hoạt bước này.

## Bộ gõ

VOS dùng Fcitx 5 với giao diện cấu hình tiếng Việt. Phiên Live mặc định khởi động ở bàn phím US (`keyboard-us`). Nhấn **Ctrl+Shift** hoặc **Ctrl+Space** để chuyển giữa EN và VI. Bạn cũng có thể chọn **Tiếng Việt** từ biểu tượng Fcitx trên khay hệ thống. Có thể chọn **Telex**, **VNI** hoặc **Bính âm** trong mục **Kiểu gõ**. Tùy chọn **Gõ không gạch chân** được bật mặc định trong cấu hình bộ gõ **Tiếng Việt**.
