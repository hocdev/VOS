#include <QDir>
#include <QSettings>
#include <unistd.h>
#include <cstdio>

int main(int, char **argv)
{
    // The vendor client caches this preference before constructing QApplication.
    {
        QSettings settings(QDir::home().filePath(".cdos/appstore/userSettingCache.ini"),
                           QSettings::IniFormat);
        const QString key = QStringLiteral("conf/updateRemindChecked");
        if (settings.value(key, true).toBool())
            settings.setValue(key, false);
    }

    argv[0] = const_cast<char *>("./cdos-appstore");
    execv(argv[0], argv);
    perror("cdos-appstore");
    return 127;
}
