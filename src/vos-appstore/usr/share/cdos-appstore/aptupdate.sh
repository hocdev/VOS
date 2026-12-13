#! /bin/sh
APPSTORE_PATH="/usr/share/cdos-appstore"

isSafeRuning() {
    local pid=$$
    local ppid=$PPID
    local prog=$(readlink /proc/${pid}/exe)
    if [ $prog = "${APPSTORE_PATH}/cdos-appstore" ] || [ $prog = "${APPSTORE_PATH}/cdos-appstore-updater" ] || [ $prog = "${APPSTORE_PATH}/cdos-appstore-datesync" ]; then
       return 0
    fi

    prog=$(readlink /proc/${ppid}/exe)
    if [ $prog = "${APPSTORE_PATH}/cdos-appstore" ] || [ $prog = "${APPSTORE_PATH}/cdos-appstore-updater" ] || [ $prog = "${APPSTORE_PATH}/cdos-appstore-datesync" ]; then
       return 0
    fi

    return 1
}

isSafeRuning || exit 255
exec apt-get update
