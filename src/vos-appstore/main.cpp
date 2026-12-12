#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPalette>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScreen>
#include <QSizePolicy>
#include <QStandardPaths>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <array>
#include <sqlite3.h>
#include "i18n.h"

struct App {
    QString package;
    QString title;
    QString description;
    QString category;
    bool installed = false;
    bool remote = false;
    QString version;
    QString installedVersion;
    bool available = true;
};

static const QString dataRoot = qEnvironmentVariable("VOS_APPSTORE_DATA", "/usr/share/vos-appstore");
static const QString repository = "https://linux.hocdev.com/nfscdos";

static QString run(const QString &program, const QStringList &arguments) {
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForFinished(5000)) return {};
    return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
}

static bool installed(const QString &package) {
    return run("dpkg-query", {"-W", "-f=${Status}", package}) == "install ok installed";
}

static QString installedVersion(const QString &package) {
    return installed(package) ? run("dpkg-query", {"-W", "-f=${Version}", package}) : QString();
}

static QString candidateVersion(const QString &package) {
    for (const QString &line : run("apt-cache", {"policy", package}).split('\n')) {
        if (line.trimmed().startsWith("Candidate:")) {
            const QString version = line.section(':', 1).trimmed();
            return version == "(none)" ? QString() : version;
        }
    }
    return {};
}

static bool newerVersion(const QString &candidate, const QString &current) {
    return !candidate.isEmpty() && !current.isEmpty() &&
           QProcess::execute("dpkg", {"--compare-versions", candidate, "gt", current}) == 0;
}

static QWidget *column(QWidget *parent = nullptr, int spacing = 0) {
    auto *widget = new QWidget(parent);
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(spacing);
    return widget;
}

static bool isDarkTheme() {
    const QString theme = run("gsettings", {"get", "org.cdos.desktop.interface", "gtk-theme"}).toLower();
    return theme.contains("dark");
}

class Store : public QWidget {
public:
    Store() : i18n(dataRoot), darkMode(isDarkTheme()) {
        setWindowTitle("VOS App Store");
        setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
        setAttribute(Qt::WA_TranslucentBackground);
        setMinimumSize(680, 460);
        resize(720, 480);
        setObjectName("window");
        setStyleSheet(darkMode ? R"(
            QWidget#window { font: 12px 'Noto Sans'; color: #e6edf3; }
            QWidget#sidebar { background: transparent; border-right: 1px solid #323b46; }
            QWidget#header { background: transparent; }
            QWidget#banner { background: #1677ed; border-radius: 9px; }
            QWidget#card { background: #1e2329; border-bottom: 1px solid #2b323b; }
            QLabel#bannerTitle { color: white; font-size: 23px; font-weight: bold; }
            QLabel#bannerText { color: #e8f3ff; font-size: 12px; }
            QLabel#heading { color: #f1f5f9; font-size: 16px; font-weight: bold; }
            QLabel#appTitle { color: #f1f5f9; font-size: 13px; font-weight: bold; }
            QLabel#muted { color: #94a3b8; font-size: 11px; }
            QLineEdit { border: 1px solid #36404d; border-radius: 6px; padding: 5px 9px; background: #2a313a; color: #e6edf3; }
            QPushButton#nav { text-align: left; border: 0; border-radius: 6px; padding: 10px 15px; background: transparent; color: #cbd5e1; }
            QPushButton#nav:hover { background: #2f3844; }
            QPushButton#nav[active="true"] { background: #1677ed; color: white; font-weight: bold; }
            QPushButton#windowButton { background: transparent; border: 0; border-radius: 5px; padding: 5px; font-size: 15px; color: #cbd5e1; }
            QPushButton#windowButton:hover { background: #2f3844; }
            QPushButton#install { background: #1677ed; color: white; border: 0; border-radius: 5px; padding: 7px 12px; }
            QPushButton#install:hover { background: #0d66d6; }
            QPushButton#install:disabled { background: #2c343e; color: #94a3b8; }
            QScrollArea { border: 0; }
        )" : R"(
            QWidget#window { font: 12px 'Noto Sans'; color: #1e293b; }
            QWidget#sidebar { background: transparent; border-right: 1px solid #e1e7f0; }
            QWidget#header { background: transparent; }
            QWidget#banner { background: #1677ed; border-radius: 9px; }
            QWidget#card { background: white; border-bottom: 1px solid #edf1f6; }
            QLabel#bannerTitle { color: white; font-size: 23px; font-weight: bold; }
            QLabel#bannerText { color: #e8f3ff; font-size: 12px; }
            QLabel#heading { color: #0f172a; font-size: 16px; font-weight: bold; }
            QLabel#appTitle { color: #0f172a; font-size: 13px; font-weight: bold; }
            QLabel#muted { color: #64748b; font-size: 11px; }
            QLineEdit { border: 1px solid #e2e8f0; border-radius: 6px; padding: 5px 9px; background: #f2f5fa; color: #1e293b; }
            QPushButton#nav { text-align: left; border: 0; border-radius: 6px; padding: 10px 15px; background: transparent; color: #475569; }
            QPushButton#nav:hover { background: #e8f1fe; }
            QPushButton#nav[active="true"] { background: #1677ed; color: white; font-weight: bold; }
            QPushButton#windowButton { background: transparent; border: 0; border-radius: 5px; padding: 5px; font-size: 15px; color: #475569; }
            QPushButton#windowButton:hover { background: #e8edf5; }
            QPushButton#install { background: #1677ed; color: white; border: 0; border-radius: 5px; padding: 7px 12px; }
            QPushButton#install:hover { background: #0d66d6; }
            QPushButton#install:disabled { background: #edf1f6; color: #64748b; }
            QScrollArea { border: 0; }
        )");
        loadApps();

        auto *root = new QHBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        auto *sidebar = new QWidget;
        sidebar->setObjectName("sidebar");
        sidebar->setFixedWidth(155);
        auto *sideLayout = new QVBoxLayout(sidebar);
        sideLayout->setContentsMargins(9, 9, 9, 14);
        sideLayout->setSpacing(4);
        auto *brand = new QLabel("◈  VOS App Store");
        brand->setFixedHeight(37);
        brand->setStyleSheet(darkMode
            ? "font-weight: bold; font-size: 13px; color: #f1f5f9"
            : "font-weight: bold; font-size: 13px; color: #0f172a");
        sideLayout->addWidget(brand);
        brand->installEventFilter(this);
        const std::array<const char *, 5> pages = {
            "Recommended", "Essentials", "Office", "All applications", "Installed"
        };
        for (int i = 0; i < int(pages.size()); ++i) {
            auto *button = new QPushButton(i18n.text(pages[i]));
            button->setObjectName("nav");
            button->setProperty("active", i == 0);
            sideLayout->addWidget(button);
            nav.push_back(button);
            connect(button, &QPushButton::clicked, this, [this, i] { page = i; render(); });
        }
        sideLayout->addStretch();
        auto *sideNote = new QLabel(i18n.text("VOS application store"));
        sideNote->setObjectName("muted");
        sideLayout->addWidget(sideNote);
        root->addWidget(sidebar);

        auto *right = new QWidget;
        auto *rightLayout = new QVBoxLayout(right);
        rightLayout->setContentsMargins(0, 0, 10, 10);
        rightLayout->setSpacing(0);
        auto *header = new QWidget;
        header->setObjectName("header");
        header->setFixedHeight(48);
        auto *headerLayout = new QHBoxLayout(header);
        headerLayout->setContentsMargins(20, 6, 9, 6);
        search = new QLineEdit;
        search->setPlaceholderText(i18n.text("Search applications"));
        search->addAction(QIcon(dataRoot + "/icons/search.svg"), QLineEdit::LeadingPosition);
        search->setFixedWidth(280);
        search->setFixedHeight(30);
        headerLayout->addWidget(search);
        auto *refresh = new QPushButton;
        refresh->setObjectName("windowButton");
        refresh->setIcon(QIcon(dataRoot + "/icons/refresh.svg"));
        refresh->setIconSize(QSize(15, 15));
        refresh->setFixedSize(30, 28);
        refresh->setToolTip(i18n.text("Refresh applications"));
        headerLayout->addWidget(refresh);
        headerLayout->addStretch();
        for (const QString &name : {QString("minimize"), QString("maximize"), QString("close")}) {
            auto *button = new QPushButton;
            button->setObjectName("windowButton");
            button->setIcon(QIcon(dataRoot + "/icons/window-" + name + ".svg"));
            button->setIconSize(QSize(14, 14));
            button->setFixedSize(30, 28);
            headerLayout->addWidget(button);
            if (name == "minimize") {
                button->setToolTip(i18n.text("Minimize window"));
                connect(button, &QPushButton::clicked, this, &QWidget::showMinimized);
            }
            else if (name == "maximize") {
                maximizeButton = button;
                button->setToolTip(i18n.text("Maximize window"));
                connect(button, &QPushButton::clicked, this, [this] {
                    isMaximized() ? showNormal() : showMaximized();
                });
            }
            else {
                button->setToolTip(i18n.text("Close window"));
                connect(button, &QPushButton::clicked, this, &QWidget::close);
            }
        }
        rightLayout->addWidget(header);
        header->installEventFilter(this);

        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        content = column(nullptr, 16);
        QPalette contentPalette = scroll->viewport()->palette();
        contentPalette.setColor(QPalette::Window, darkMode ? QColor("#1e2329") : Qt::white);
        scroll->viewport()->setPalette(contentPalette);
        scroll->viewport()->setAutoFillBackground(true);
        content->setPalette(contentPalette);
        content->setAutoFillBackground(true);
        scroll->setWidget(content);
        rightLayout->addWidget(scroll, 1);
        root->addWidget(right, 1);

        connect(search, &QLineEdit::textChanged, this, [this] { render(); });
        connect(refresh, &QPushButton::clicked, this, [this] { loadApps(); render(); });
        render();
    }

private:
    I18n i18n;
    bool darkMode = false;
    QPoint dragOffset;
    bool dragging = false;
    QPushButton *maximizeButton = nullptr;

    QPainterPath windowShape() const {
        QPainterPath shape;
        shape.addRoundedRect(QRectF(rect()), 10, 10);
        return shape;
    }

    void changeEvent(QEvent *event) override {
        if (event->type() == QEvent::WindowStateChange && maximizeButton) {
            const bool maximized = isMaximized();
            maximizeButton->setIcon(QIcon(dataRoot +
                (maximized ? "/icons/window-restore.svg" : "/icons/window-maximize.svg")));
            maximizeButton->setToolTip(i18n.text(maximized ? "Restore window" : "Maximize window"));
        }
        QWidget::changeEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QPainterPath shape = windowShape();
        painter.setClipPath(shape);
        painter.fillRect(rect(), darkMode ? QColor("#1e2329") : Qt::white);
        painter.fillRect(QRect(0, 0, 155, height()), darkMode ? QColor("#252b33") : QColor("#f0f4fa"));
        painter.setPen(darkMode ? QColor("#36404d") : QColor("#d9e1ec"));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
    }

    bool eventFilter(QObject *watched, QEvent *event) override {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton && !isMaximized()) {
                dragOffset = mouse->globalPos() - pos();
                dragging = true;
            }
        } else if (event->type() == QEvent::MouseMove && dragging) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            move(mouse->globalPos() - dragOffset);
            return true;
        } else if (event->type() == QEvent::MouseButtonRelease) {
            dragging = false;
        }
        return QWidget::eventFilter(watched, event);
    }

    enum class Action { Install, Upgrade, Remove, Unavailable };
    QVector<App> apps;
    QVector<QPushButton *> nav;
    QLineEdit *search = nullptr;
    QWidget *content = nullptr;
    QProcess *installProcess = nullptr;
    int page = 0;

    static Action actionFor(const App &app) {
        if (!app.installed) return app.available ? Action::Install : Action::Unavailable;
        return app.available && newerVersion(app.version, app.installedVersion)
                   ? Action::Upgrade : Action::Remove;
    }

    QString actionLabel(Action action) const {
        switch (action) {
            case Action::Install: return i18n.text("Install");
            case Action::Upgrade:
            case Action::Unavailable: return i18n.text("Update");
            case Action::Remove: return i18n.text("Remove");
        }
        return {};
    }

    bool confirmAction(const QString &title, const QString &question) {
        QMessageBox box(QMessageBox::Question, title, question, QMessageBox::NoButton, this);
        box.addButton(i18n.text("Cancel"), QMessageBox::RejectRole);
        auto *confirm = box.addButton(i18n.text("Continue"), QMessageBox::AcceptRole);
        box.exec();
        return box.clickedButton() == confirm;
    }

    void showWarning(const QString &title, const QString &message) {
        QMessageBox box(QMessageBox::Warning, title, message, QMessageBox::NoButton, this);
        box.addButton(i18n.text("OK"), QMessageBox::AcceptRole);
        box.exec();
    }

    void perform(const App &app, Action action) {
        if (action == Action::Unavailable || installProcess) return;
        const QString label = actionLabel(action);
        const char *questionKey = action == Action::Install ? "Install %1?" :
                                  action == Action::Upgrade ? "Update %1?" : "Remove %1?";
        QString question = i18n.text(questionKey).arg(app.title);
        if (action == Action::Remove) question += "\n" + i18n.text("Personal settings will be kept.");
        if (!confirmAction(label, question)) return;
        const QString operation = action == Action::Install ? "install" :
                                  action == Action::Upgrade ? "upgrade" : "remove";
        auto *process = new QProcess(this);
        process->setProcessChannelMode(QProcess::MergedChannels);
        installProcess = process;
        connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
                [this, process, app, action, label](int code, QProcess::ExitStatus exitStatus) {
            const QString output = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
            installProcess = nullptr;
            process->deleteLater();
            const bool success = code == 0 && exitStatus == QProcess::NormalExit;
            loadApps();
            render();
            if (!success) {
                showWarning(i18n.text("Failed to %1").arg(label.toLower()),
                    output.isEmpty() ? i18n.text("Check the connection and APT repository status.") : output.right(1800));
                return;
            }
            if (app.package == "fcitx5-ngosen") {
                QProcess::startDetached("fcitx5", {"-rd"});
                if (action == Action::Install) {
                    QTimer::singleShot(1200, this, [] {
                        QProcess::startDetached("fcitx5-ngosen-settings", {"--after-install"});
                    });
                }
            }
        });
        process->start("pkexec", {"/usr/libexec/vos-appstore-action", operation,
                                  app.remote ? "remote" : "local", app.package,
                                  app.remote && action != Action::Remove ? app.version : "-"});
        if (!process->waitForStarted(3000)) {
            installProcess = nullptr;
            process->deleteLater();
            showWarning("VOS App Store", i18n.text("Could not start the package manager."));
            return;
        }
        render();
    }

    void loadApps() {
        apps.clear();
        struct Featured {
            const char *package;
            const char *title;
            const char *summary;
            const char *category;
        };
        const std::array<Featured, 6> featured = {{
            {"libreoffice-writer", "LibreOffice Writer", "Word processing and documents", "Office"},
            {"gimp", "GIMP", "Image editing", "Graphics"},
            {"vlc", "VLC", "Video and music playback", "Entertainment"},
            {"audacity", "Audacity", "Audio recording and editing", "Entertainment"},
            {"geany", "Geany", "Text and code editing", "Development"},
            {"filezilla", "FileZilla", "File transfer over FTP and SFTP", "Internet"}
        }};
        sqlite3 *db = nullptr;
        QByteArray databasePath = (dataRoot + "/catalog.db").toLocal8Bit();
        const bool dbOk = sqlite3_open_v2(databasePath.constData(), &db, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK;
        for (const auto &item : featured) {
            QString name = QString::fromLatin1(item.package);
            if (dbOk) {
                sqlite3_stmt *query = nullptr;
                if (sqlite3_prepare_v2(db, "SELECT 1 FROM cos_software WHERE software = ? LIMIT 1", -1, &query, nullptr) != SQLITE_OK) continue;
                QByteArray packageName = name.toUtf8();
                sqlite3_bind_text(query, 1, packageName.constData(), -1, SQLITE_TRANSIENT);
                const bool found = sqlite3_step(query) == SQLITE_ROW;
                sqlite3_finalize(query);
                if (!found) continue;
            }
            if (run("apt-cache", {"show", name}).isEmpty()) continue;
            App app{name, QString::fromLatin1(item.title), i18n.text(item.summary),
                    QString::fromLatin1(item.category), installed(name), false,
                    candidateVersion(name), installedVersion(name), true};
            apps.push_back(app);
        }
        if (db) sqlite3_close(db);
        QString index = run("wget", {"-q", "-T", "5", "-O", "-",
            repository + "/dists/3.0/softwarecenter/binary-amd64/Packages"});
        const QString cachePath = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/Packages";
        if (!index.isEmpty()) {
            QDir().mkpath(QFileInfo(cachePath).path());
            QFile cache(cachePath);
            if (cache.open(QIODevice::WriteOnly)) cache.write(index.toUtf8());
        } else {
            QFile cache(cachePath);
            if (cache.open(QIODevice::ReadOnly)) index = QString::fromUtf8(cache.readAll());
        }
        const QRegularExpression validName("^[a-z0-9][a-z0-9+.-]*$");
        QMap<QString, App> remoteApps;
        for (const QString &paragraph : index.split("\n\n", Qt::SkipEmptyParts)) {
            QString package, description, version;
            for (const QString &line : paragraph.split('\n')) {
                if (line.startsWith("Package:")) package = line.mid(8).trimmed();
                else if (line.startsWith("Description:")) description = line.mid(12).trimmed();
                else if (line.startsWith("Version:")) version = line.mid(8).trimmed();
            }
            if (!validName.match(package).hasMatch() || version.isEmpty()) continue;
            bool exists = false;
            for (const App &app : apps) if (app.package == package) exists = true;
            if (exists) continue;
            if (remoteApps.contains(package) &&
                QProcess::execute("dpkg", {"--compare-versions", version, "gt", remoteApps[package].version}) != 0)
                continue;
            QString title = description.isEmpty() ? package : description;
            QString category = package.startsWith("fcitx") ? "Input Methods" : "VOS Repository";
            const bool available = package != "fcitx5-ngosen" ||
                QProcess::execute("dpkg", {"--compare-versions", version, "ge", "1:1.15.3-1+vos2"}) == 0;
            remoteApps[package] = {package, title, package + " · linux.hocdev.com", category,
                                   installed(package), true, version, installedVersion(package), available};
        }
        if (!remoteApps.contains("fcitx5-ngosen") && installed("fcitx5-ngosen")) {
            const QString version = installedVersion("fcitx5-ngosen");
            remoteApps["fcitx5-ngosen"] = {"fcitx5-ngosen", "Ngõ Sen", i18n.text("Vietnamese input method"), "Input Methods",
                                             true, true, version, version, false};
        }
        for (const App &app : remoteApps) apps.prepend(app);
    }

    QWidget *card(const App &app) {
        auto *box = new QWidget;
        box->setObjectName("card");
        auto *layout = new QHBoxLayout(box);
        layout->setContentsMargins(10, 7, 0, 7);
        layout->setSpacing(10);
        auto *icon = new QLabel;
        icon->setFixedSize(46, 46);
        QPixmap pix(dataRoot + "/icons/" + app.package + ".png");
        if (pix.isNull()) pix.load(dataRoot + "/icon.png");
        icon->setPixmap(pix.scaled(46, 46, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        layout->addWidget(icon);
        auto *texts = column(box, 2);
        auto *textLayout = qobject_cast<QVBoxLayout *>(texts->layout());
        auto *title = new QLabel(app.title);
        title->setObjectName("appTitle");
        textLayout->addWidget(title);
        auto *summary = new QLabel(app.description);
        summary->setObjectName("muted");
        summary->setToolTip(app.description);
        summary->setText(summary->fontMetrics().elidedText(app.description, Qt::ElideRight, 140));
        summary->setMaximumWidth(140);
        textLayout->addWidget(summary);
        auto *category = new QLabel(i18n.text(app.category));
        category->setStyleSheet("color: #2476d8; font-size: 10px");
        textLayout->addWidget(category);
        layout->addWidget(texts, 1);
        const Action action = actionFor(app);
        auto *install = new QPushButton(actionLabel(action));
        install->setObjectName("install");
        install->setFixedWidth(81);
        install->setEnabled(action != Action::Unavailable && installProcess == nullptr);
        connect(install, &QPushButton::clicked, this, [this, app, action] { perform(app, action); });
        if (action == Action::Upgrade) {
            auto *more = new QPushButton("⋮");
            more->setToolTip(i18n.text("More options"));
            more->setEnabled(installProcess == nullptr);
            more->setFixedWidth(24);
            layout->addWidget(more);
            connect(more, &QPushButton::clicked, this, [this, more, app] {
                QMenu menu;
                auto *remove = menu.addAction(i18n.text("Remove %1").arg(app.title));
                connect(remove, &QAction::triggered, this, [this, app] { perform(app, Action::Remove); });
                menu.exec(more->mapToGlobal(QPoint(0, more->height())));
            });
        }
        layout->addWidget(install);
        return box;
    }

    void render() {
        auto *layout = qobject_cast<QVBoxLayout *>(content->layout());
        while (auto *item = layout->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        for (int i = 0; i < nav.size(); ++i) {
            nav[i]->setProperty("active", i == page);
            nav[i]->style()->unpolish(nav[i]);
            nav[i]->style()->polish(nav[i]);
        }
        layout->setContentsMargins(20, 18, 20, 20);
        if (page == 0 && search->text().isEmpty()) {
            auto *banner = new QWidget;
            banner->setObjectName("banner");
            banner->setFixedHeight(135);
            auto *bannerLayout = new QHBoxLayout(banner);
            bannerLayout->setContentsMargins(24, 15, 24, 15);
            auto *copy = column(banner, 9);
            auto *copyLayout = qobject_cast<QVBoxLayout *>(copy->layout());
            copyLayout->addStretch();
            auto *title = new QLabel("LibreOffice Writer");
            title->setObjectName("bannerTitle");
            copyLayout->addWidget(title);
            auto *subtitle = new QLabel(i18n.text("Create documents and work efficiently on VOS"));
            subtitle->setObjectName("bannerText");
            copyLayout->addWidget(subtitle);
            copyLayout->addStretch();
            bannerLayout->addWidget(copy, 1);
            auto *picture = new QLabel;
            picture->setPixmap(QPixmap(dataRoot + "/icons/libreoffice-writer.png").scaled(100, 100, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            bannerLayout->addWidget(picture);
            layout->addWidget(banner);
        }
        const std::array<const char *, 5> titles = {
            "Featured applications", "Essentials", "Office applications", "All applications", "Installed"
        };
        auto *heading = new QLabel(i18n.text(titles[page]));
        heading->setObjectName("heading");
        layout->addWidget(heading);
        QVector<App> matches;
        for (const App &app : apps) {
            if (page == 1 && !QStringList{"libreoffice-writer", "vlc", "filezilla"}.contains(app.package)) continue;
            if (page == 2 && app.category != "Office") continue;
            if (page == 4 && !app.installed) continue;
            if (!search->text().isEmpty() && !app.title.contains(search->text(), Qt::CaseInsensitive) &&
                !app.package.contains(search->text(), Qt::CaseInsensitive)) continue;
            matches.push_back(app);
        }
        for (int i = 0; i < matches.size(); i += 2) {
            auto *row = new QWidget;
            auto *rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            rowLayout->setSpacing(12);
            auto *left = card(matches[i]);
            left->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            rowLayout->addWidget(left, 1);
            if (i + 1 < matches.size()) {
                auto *right = card(matches[i + 1]);
                right->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
                rowLayout->addWidget(right, 1);
            } else {
                auto *empty = new QWidget;
                empty->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
                rowLayout->addWidget(empty, 1);
            }
            layout->addWidget(row);
        }
        if (matches.isEmpty()) layout->addWidget(new QLabel(i18n.text("No matching applications found.")));
        layout->addStretch();
    }
};

int main(int argc, char **argv) {
    QApplication application(argc, argv);
    Store store;
    store.showNormal();
    QTimer::singleShot(350, &store, [&store, &application] {
        store.setWindowState(Qt::WindowNoState);
        store.showNormal();
        QRect initial(QPoint(0, 0), QSize(720, 480));
        initial.moveCenter(application.primaryScreen()->availableGeometry().center());
        store.setGeometry(initial);
    });
    return application.exec();
}
