#pragma once

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QString>

class I18n {
public:
    explicit I18n(const QString &dataRoot) {
        bool vietnamese = false;
        for (const QString &language : QLocale::system().uiLanguages()) {
            if (language == "vi" || language.startsWith("vi-")) {
                vietnamese = true;
                break;
            }
        }
        if (!vietnamese) return;

        QFile file(dataRoot + "/i18n/vi.json");
        if (!file.open(QIODevice::ReadOnly)) return;
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
        if (document.isObject()) translations = document.object();
    }

    QString text(const char *english) const {
        return text(QString::fromUtf8(english));
    }

    QString text(const QString &english) const {
        return translations.value(english).toString(english);
    }

private:
    QJsonObject translations;
};
