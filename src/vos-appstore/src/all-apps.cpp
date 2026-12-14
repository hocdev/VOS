#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QTimer>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <functional>

static bool validPackage(const QString &name)
{
    static const QRegularExpression pattern(QStringLiteral("\\A[a-z0-9][a-z0-9+.-]+\\z"));
    return pattern.match(name).hasMatch();
}

static QStringList packageArguments(const QString &action, const QString &name)
{
    return {"/usr/share/vos-appstore/vos-package-action", action, name};
}

static QString desktopLauncher(const QByteArray &packageFiles)
{
    for (const auto &path : QString::fromLocal8Bit(packageFiles).split('\n')) {
        if (path.startsWith("/usr/share/applications/") && path.endsWith(".desktop"))
            return path;
    }
    return {};
}

class AllApps : public QWidget {
public:
    explicit AllApps(int checkSection = -1) : checkCatalogue(checkSection >= 0)
    {
        setWindowTitle(QStringLiteral("VOS Store"));
        auto *layout = new QVBoxLayout(this);
        heading.setText(label("All Apps", "Tất cả ứng dụng", "所有软件"));
        auto font = heading.font();
        font.setPointSize(18);
        font.setBold(true);
        heading.setFont(font);
        layout->addWidget(&heading);
        auto *filters = new QHBoxLayout;
        sections.addItem(heading.text());
        sections.addItem(label("Hot Apps", "Ứng dụng phổ biến", "热门应用"));
        sections.addItem(label("Drivers", "Trình điều khiển", "驱动程序"));
        sections.addItem(label("My Apps", "Ứng dụng của tôi", "我的应用"));
        categories.addItem(heading.text(), QString());
        for (auto *filter : {&sections, &categories}) {
            filter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            filter->setMinimumContentsLength(8);
            filter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        }
        search.setPlaceholderText(label("Search applications", "Tìm ứng dụng", "搜索应用"));
        filters->addWidget(&sections);
        filters->addWidget(&categories);
        layout->addLayout(filters);
        layout->addWidget(&search);
        apps.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        layout->addWidget(&apps, 1);
        auto *actions = new QGridLayout;
        install.setText(label("Install", "Cài đặt", "安装"));
        open.setText(label("Open", "Mở", "打开"));
        details.setText(label("Details", "Chi tiết", "详情"));
        remove.setText(label("Remove", "Gỡ cài đặt", "卸载"));
        update.setText(label("Update", "Cập nhật", "更新"));
        actions->addWidget(&details, 0, 0);
        actions->addWidget(&open, 0, 1);
        actions->addWidget(&install, 1, 0);
        actions->addWidget(&update, 1, 1);
        actions->addWidget(&remove, 1, 2);
        layout->addLayout(actions);
        status.setTextFormat(Qt::PlainText);
        status.setWordWrap(true);
        layout->addWidget(&status);
        auto *navigation = new QHBoxLayout;
        previous.setText(label("Previous", "Trang trước", "上一页"));
        next.setText(label("Next", "Trang sau", "下一页"));
        navigation->addStretch();
        navigation->addWidget(&previous);
        navigation->addWidget(&pageLabel);
        navigation->addWidget(&next);
        layout->addLayout(navigation);

        debounce.setSingleShot(true);
        debounce.setInterval(300);
        connect(&search, &QLineEdit::textChanged, this, [this] { debounce.start(); });
        connect(&debounce, &QTimer::timeout, this, [this] { loadApps(1); });
        connect(&categories, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this] { debounce.stop(); loadApps(1); });
        connect(&sections, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
            debounce.stop();
            heading.setText(sections.currentText());
            categories.setEnabled(sections.currentIndex() == 0);
            search.setEnabled(sections.currentIndex() == 0 || sections.currentIndex() == 2);
            loadApps(1);
        });
        connect(&previous, &QPushButton::clicked, this, [this] { loadApps(page - 1); });
        connect(&next, &QPushButton::clicked, this, [this] { loadApps(page + 1); });
        connect(&apps, &QListWidget::currentItemChanged, this, [this] { checkInstalled(); });
        connect(&apps, &QListWidget::itemDoubleClicked, this, [this] { showDetails(); });
        connect(&details, &QPushButton::clicked, this, [this] { showDetails(); });
        connect(&open, &QPushButton::clicked, this, [this] { openPackage(); });
        connect(&install, &QPushButton::clicked, this, [this] { changePackage("install"); });
        connect(&update, &QPushButton::clicked, this, [this] { changePackage("update"); });
        connect(&remove, &QPushButton::clicked, this, [this] { changePackage("remove"); });
        connect(&packageJob, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus exitStatus) {
            checkInstalled();
            if (exitStatus == QProcess::NormalExit && code == 0) {
                status.setText(label("Package operation completed", "Đã hoàn tất thao tác", "操作完成"));
                if (sections.currentIndex() == 3) loadApps(1);
            } else if (exitStatus == QProcess::NormalExit && code == 126) {
                status.setText(label("Authentication cancelled", "Đã hủy xác thực", "已取消身份验证"));
            } else if (exitStatus == QProcess::NormalExit && code == 127) {
                status.setText(label("Authentication unavailable or denied",
                                     "Không thể xác thực hoặc yêu cầu bị từ chối", "无法验证身份或请求被拒绝"));
            } else {
                reportPackageError();
            }
        });
        connect(&packageJob, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                updateActions();
                reportPackageError();
            }
        });
        updateActions();

        request("category/softwareCategory/queryAllList", {}, [this](const QJsonValue &result) {
            for (const auto &entry : result.toArray()) {
                const auto category = entry.toObject();
                const auto id = category.value("id").toString();
                if (!id.isEmpty()) categories.addItem(category.value("title").toString(), id);
            }
        });
        request("software/group/queryAllList", {}, [this](const QJsonValue &result) {
            for (const auto &entry : result.toArray()) {
                const auto group = entry.toObject();
                const auto id = group.value("id").toString();
                const auto translation = group.value("entitle").toString();
                if (!id.isEmpty())
                    sections.addItem(locale.language() == QLocale::Chinese || translation.isEmpty()
                                     ? group.value("title").toString() : translation, id);
            }
        });
        if (checkSection > 0)
            sections.setCurrentIndex(checkSection);
        else
            loadApps(1);
    }

private:
    const QLocale locale = QLocale::system();
    QNetworkAccessManager network;
    QComboBox sections, categories;
    QLineEdit search;
    QListWidget apps;
    QLabel heading, status, pageLabel;
    QPushButton previous, next;
    QPushButton install, update, remove, open, details;
    QProcess packageJob;
    QTimer debounce;
    int page = 1;
    int generation = 0;
    int selectionGeneration = 0;
    bool installed = false;
    bool packageStateKnown = false;
    const bool checkCatalogue;

    QString selectedPackage() const
    {
        const auto *item = apps.currentItem();
        if (!item) return {};
        const auto name = item->data(Qt::UserRole).toString();
        return validPackage(name) ? name : QString();
    }

    void updateActions()
    {
        const auto *item = apps.currentItem();
        const bool ready = packageJob.state() == QProcess::NotRunning && packageStateKnown;
        install.setEnabled(ready && !installed);
        update.setEnabled(ready && installed);
        remove.setEnabled(ready && installed);
        open.setEnabled(ready && installed);
        details.setEnabled(item && !item->data(Qt::UserRole + 1).toString().isEmpty());
    }

    void checkInstalled()
    {
        const auto name = selectedPackage();
        const int serial = ++selectionGeneration;
        packageStateKnown = false;
        updateActions();
        if (name.isEmpty()) return;

        auto *query = new QProcess(this);
        connect(query, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, query, serial](int code, QProcess::ExitStatus exitStatus) {
            const auto state = query->readAllStandardOutput().trimmed();
            query->deleteLater();
            if (serial != selectionGeneration) return;
            packageStateKnown = exitStatus == QProcess::NormalExit && (code == 0 || code == 1);
            installed = code == 0 && state == "installed";
            updateActions();
        });
        connect(query, &QProcess::errorOccurred, query, [query](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) query->deleteLater();
        });
        query->start("/usr/bin/dpkg-query", {"-W", "-f=${db:Status-Status}", "--", name});
    }

    void showDetails()
    {
        const auto *item = apps.currentItem();
        if (!item) return;
        const auto id = item->data(Qt::UserRole + 1).toString();
        if (id.isEmpty()) return;
        QUrlQuery query;
        query.addQueryItem("softwareId", id);
        request("software/getSoftwareById", query, [this](const QJsonValue &result) {
            const auto app = result.toObject();
            QMessageBox dialog(this);
            dialog.setWindowTitle(windowTitle());
            dialog.setTextFormat(Qt::PlainText);
            dialog.setText(app.isEmpty()
                ? label("Could not load details", "Không tải được chi tiết", "无法加载详情")
                : app.value("title").toString());
            dialog.setDetailedText(app.value("description").toString());
            dialog.exec();
        });
    }

    void openPackage()
    {
        const auto name = selectedPackage();
        if (name.isEmpty()) return;
        auto *listing = new QProcess(this);
        connect(listing, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                this, [this, listing](int code, QProcess::ExitStatus exitStatus) {
            const auto path = desktopLauncher(listing->readAllStandardOutput());
            listing->deleteLater();
            if (code == 0 && exitStatus == QProcess::NormalExit && !path.isEmpty() &&
                QProcess::startDetached("/usr/bin/gio", {"launch", path})) return;
            status.setText(label("No desktop launcher found", "Không tìm thấy lối mở ứng dụng",
                                 "找不到桌面启动器"));
        });
        connect(listing, &QProcess::errorOccurred, listing, [listing](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) listing->deleteLater();
        });
        listing->start("/usr/bin/dpkg-query", {"-L", name});
    }

    void reportPackageError()
    {
        QMessageBox message(QMessageBox::Warning, windowTitle(),
                           label("Package operation failed", "Thao tác gói thất bại", "软件包操作失败"),
                           QMessageBox::Ok, this);
        const auto details = QString::fromLocal8Bit(packageJob.readAll()).trimmed();
        message.setDetailedText(details.isEmpty() ? packageJob.errorString() : details);
        message.exec();
    }

    void changePackage(const QString &action)
    {
        const auto name = selectedPackage();
        if (name.isEmpty() || packageJob.state() != QProcess::NotRunning) return;
        if (action == "remove" &&
            QMessageBox::question(this, windowTitle(),
                label("Remove %1?", "Gỡ %1?", "卸载 %1？").arg(name)) != QMessageBox::Yes) return;

        packageJob.setProcessChannelMode(QProcess::MergedChannels);
        auto arguments = packageArguments(action, name);
        arguments.prepend("--disable-internal-agent");
        packageJob.start("/usr/bin/pkexec", arguments);
        updateActions();
        status.setText(label("Working on %1…", "Đang xử lý %1…", "正在处理 %1…").arg(name));
    }

    QString label(const char *en, const char *vi, const char *zh) const
    {
        if (locale.language() == QLocale::Vietnamese) return QString::fromUtf8(vi);
        if (locale.language() == QLocale::Chinese) return QString::fromUtf8(zh);
        return QString::fromUtf8(en);
    }

    void request(const QString &endpoint, QUrlQuery query,
                 std::function<void(const QJsonValue &)> done)
    {
        QUrl url(QStringLiteral("https://linux.hocdev.com/COS_SoftWareCenter/") +
                 endpoint + QStringLiteral("/index.php"));
        query.addQueryItem("language", locale.bcp47Name());
        url.setQuery(query);
        QNetworkRequest req(url);
        req.setTransferTimeout(15000);
        auto *reply = network.get(req);
        connect(reply, &QNetworkReply::finished, this, [reply, done] {
            const auto response = QJsonDocument::fromJson(reply->readAll()).object();
            const bool success = reply->error() == QNetworkReply::NoError &&
                                 response.value("success").toBool();
            reply->deleteLater();
            done(success ? response.value("result") : QJsonValue());
        });
    }

    void loadApps(int wantedPage)
    {
        const int serial = ++generation;
        previous.setEnabled(false);
        next.setEnabled(false);
        status.setText(label("Loading applications…", "Đang tải ứng dụng…", "正在加载应用…"));
        if (sections.currentIndex() == 3) {
            pageLabel.clear();
            auto *listing = new QProcess(this);
            connect(listing, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                    [this, listing, serial](int code, QProcess::ExitStatus exitStatus) {
                const auto lines = QString::fromUtf8(listing->readAllStandardOutput()).split('\n');
                listing->deleteLater();
                if (serial != generation) return;
                apps.clear();
                if (code != 0 || exitStatus != QProcess::NormalExit) {
                    status.setText(label("Could not read installed packages", "Không đọc được gói đã cài",
                                         "无法读取已安装的软件包"));
                    if (checkCatalogue) QCoreApplication::exit(1);
                    return;
                }
                for (const auto &line : lines) {
                    const auto fields = line.split('\t');
                    if (fields.size() != 3 || fields[2] != "installed") continue;
                    auto *item = new QListWidgetItem(fields[0] + "   " + fields[1], &apps);
                    item->setData(Qt::UserRole, fields[0]);
                }
                status.clear();
                if (checkCatalogue) {
                    qInfo("%s: %d installed packages", qPrintable(heading.text()), apps.count());
                    QCoreApplication::exit(apps.count() > 0 ? 0 : 1);
                }
            });
            connect(listing, &QProcess::errorOccurred, this, [this, listing, serial](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart) return;
                listing->deleteLater();
                if (serial == generation)
                    status.setText(label("Could not read installed packages", "Không đọc được gói đã cài",
                                         "无法读取已安装的软件包"));
                if (checkCatalogue) QCoreApplication::exit(1);
            });
            listing->start("/usr/bin/dpkg-query", {"-W", "-f=${Package}\\t${Version}\\t${db:Status-Status}\\n"});
            return;
        }
        QUrlQuery query;
        const bool hot = sections.currentIndex() == 1;
        const bool drivers = sections.currentIndex() == 2;
        query.addQueryItem("pageNo", QString::number(wantedPage));
        query.addQueryItem("pageSize", "20");
        if (!drivers) query.addQueryItem("categoryId", categories.currentData().toString());
        if (!hot) query.addQueryItem("keyword", search.text().trimmed());
        QString endpoint = "software/queryPageListByCategoryId";
        if (hot) endpoint = "software/hotapp/queryAllList";
        if (drivers) endpoint = "drive/driveInfo/queryPageListByCategoryId";
        if (sections.currentIndex() > 3) {
            endpoint = "software/group/querySoftwarePageListByGroupId";
            query.addQueryItem("groupId", sections.currentData().toString());
            query.removeAllQueryItems("keyword");
        }
        request(endpoint, query,
                [this, serial, wantedPage, hot, drivers](const QJsonValue &result) {
            if (serial != generation) return;
            apps.clear();
            if (hot ? !result.isArray() : !result.isObject()) {
                status.setText(label("Could not load applications", "Không tải được danh sách ứng dụng",
                                     "无法加载应用"));
                pageLabel.clear();
                previous.setEnabled(wantedPage > 1);
                page = wantedPage;
                if (checkCatalogue) QCoreApplication::exit(1);
                return;
            }
            const auto data = result.toObject();
            page = wantedPage;
            const int pages = qMax(1, data.value("pages").toInt());
            const auto entries = hot ? result.toArray() : data.value("records").toArray();
            for (const auto &entry : entries) {
                const auto app = entry.toObject();
                const auto title = app.value(drivers ? "driveName" : "title").toString();
                const auto summary = app.value(drivers ? "packageName" : "short_desc").toString().simplified();
                auto *item = new QListWidgetItem(summary.isEmpty() ? title : title + "\n" + summary, &apps);
                item->setData(Qt::UserRole, app.value("packageName").toString());
                if (!drivers) item->setData(Qt::UserRole + 1, app.value("id").toString());
                item->setSizeHint(QSize(0, 52));
            }
            status.setText(apps.count() ? QString() :
                           label("No applications found", "Không tìm thấy ứng dụng", "未找到应用"));
            pageLabel.setText(QStringLiteral("%1 / %2").arg(page).arg(pages));
            previous.setEnabled(page > 1);
            next.setEnabled(page < pages);
            if (checkCatalogue) {
                qInfo("%s: %d applications, page %d of %d",
                      qPrintable(heading.text()), apps.count(), page, pages);
                QCoreApplication::exit(apps.count() > 0 ? 0 : 1);
            }
        });
    }
};

int main(int argc, char **argv)
{
    if (argc > 1 && QByteArray(argv[1]) == "--package-action") {
        QCoreApplication app(argc, argv);
        const auto arguments = app.arguments();
        if (arguments.size() != 4 || !validPackage(arguments.at(3))) return 2;
        const auto action = arguments.at(2);
        const auto name = arguments.at(3);
        if (action == "install" || action == "update" || action == "remove")
            return QProcess::execute("/usr/bin/pkexec", packageArguments(action, name));
        if (action != "open") return 2;
        QProcess listing;
        listing.start("/usr/bin/dpkg-query", {"-L", name});
        if (!listing.waitForFinished(5000) || listing.exitStatus() != QProcess::NormalExit ||
            listing.exitCode() != 0) return 1;
        const auto path = desktopLauncher(listing.readAllStandardOutput());
        return path.isEmpty() ? 1 : QProcess::execute("/usr/bin/gio", {"launch", path});
    }
    QApplication app(argc, argv);
    app.setDesktopFileName(QStringLiteral("vos-appstore"));
    app.setWindowIcon(QIcon(QStringLiteral("/usr/share/pixmaps/cdos-appstore.png")));
    const QStringList checks{"--check-catalogue", "--check-hot-apps", "--check-drivers", "--check-my-apps"};
    int checkSection = -1;
    for (int i = 0; i < checks.size(); ++i)
        if (app.arguments().contains(checks.at(i))) { checkSection = i; break; }
    AllApps window(checkSection);
    if (checkSection >= 0) return app.exec();
    const auto available = window.screen()->availableGeometry().size();
    window.resize(QSize(780, 560).boundedTo(available - QSize(32, 32)));
    window.show();
    return app.exec();
}
