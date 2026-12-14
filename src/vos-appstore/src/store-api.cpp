// Qt 5 compatibility for the two prebuilt VOS store executables.
#include <QApplication>
#include <QHttpMultiPart>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QWidget>
#include <QScreen>
#include <QScrollArea>
#include <QLabel>
#include <QSizePolicy>
#include <QSqlDatabase>
#include <QStandardPaths>
#include <QDir>
#include <QUrlQuery>
#include <sqlite3.h>
#include <dlfcn.h>

// Supply only the ABI expected by the original UI. No account files or cloud service.
class Ccaccount {
public:
    Ccaccount();
    const char *getToken(QString);
    QString getTokenFilePath(QString);
    void logOut(QString);
};
Ccaccount::Ccaccount() = default;
const char *Ccaccount::getToken(QString) { return nullptr; }
QString Ccaccount::getTokenFilePath(QString) { return {}; }
void Ccaccount::logOut(QString) {}

namespace {
class LocalStoreUi final : public QObject {
public:
    using QObject::QObject;
    static void fitCategory(QWidget *page)
    {
        auto *banner = page->findChild<QLabel *>("bigImage_label");
        auto *title = page->findChild<QWidget *>("serialAppTitle_label");
        if (!banner || !title) return;
        QWidget *viewport = page;
        for (auto *parent = banner->parentWidget(); parent && parent != page;
             parent = parent->parentWidget()) {
            if (parent->objectName() == "qt_scrollarea_viewport") {
                viewport = parent;
                break;
            }
        }
        const auto origin = banner->mapToGlobal(QPoint());
        const int width = viewport->width() - viewport->mapFromGlobal(origin).x() - 16;
        const int slotHeight = title->mapToGlobal(QPoint()).y() - origin.y();
        if (width <= 0 || slotHeight <= 0) return;
        const QSize size(qMin(780, width), qMin(slotHeight, qMin(780, width) * 250 / 780));
        if (size.isEmpty()) return;
        banner->setScaledContents(true);
        if (banner->minimumSize() != size || banner->maximumSize() != size)
            banner->setFixedSize(size);
        banner->lower();
    }
    static void fitHome(QScrollArea *scroll)
    {
        auto *content = scroll->widget();
        if (!content) return;
        auto *box = content->findChild<QWidget *>("box_widget");
        auto *banner = content->findChild<QWidget *>("switcher_widget");
        if (!box || !banner) return;
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        const int viewportWidth = scroll->viewport()->width();
        if (viewportWidth <= 0) return;
        // Keep the home page and its header within the viewport at every size.
        const int width = qMax(1, viewportWidth - 42);
        content->setMinimumWidth(0);
        content->setMaximumWidth(viewportWidth);
        const int imageWidth = qMin(width, 780);
        const int height = qMax(1, imageWidth * 250 / 780);
        box->setMinimumWidth(0);
        box->setMaximumWidth(width);
        banner->setMinimumWidth(0);
        banner->setMaximumWidth(width);
        banner->setFixedHeight(height);
        for (auto *part : banner->findChildren<QWidget *>()) {
            if (part->objectName() == "switchContent_widget" ||
                part->objectName() == "image_label" || part->inherits("CarouselImageW"))
                part->setFixedSize(imageWidth, height);
        }
        // The Hot Apps title and View All share this row. Constrain it so the
        // trailing label cannot widen the page and trigger a horizontal bar.
        if (auto *header = content->findChild<QWidget *>("hotText_widget")) {
            header->setMinimumWidth(0);
            header->setMaximumWidth(width);
            if (header->width() != width)
                header->resize(width, header->height());
            if (auto *title = header->findChild<QLabel *>("hotText_label"))
                title->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            if (auto *all = header->findChild<QLabel *>("showAll_lebel")) {
                all->setFixedWidth(all->sizeHint().width());
                all->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            }
        }
        for (const auto *name : {"hotApp_widget", "hotContet_widget"}) {
            if (auto *section = content->findChild<QWidget *>(name)) {
                section->setMinimumWidth(0);
                section->setMaximumWidth(width);
            }
        }
        const int col = qMax(1, qMin(248, (width - 36) / 3));
        for (auto *card : box->findChildren<QWidget *>("PublicIconWithAppDetailForm")) {
            card->setFixedWidth(col);
            for (auto *child : card->findChildren<QWidget *>())
                if (child->inherits("PublicIconWithDetailPushButton") || child->inherits("QLabel"))
                    child->setFixedWidth(col);
        }
    }
    static void fitWindow(QWidget *window)
    {
        auto *body = window->findChild<QWidget *>("Widget", Qt::FindDirectChildrenOnly);
        if (!body || !window->screen() || window->isMinimized()) return;
        const QRect area = window->screen()->availableGeometry();
        const QRect inset = area.adjusted(16, 16, -16, -16);
        const QSize limit = inset.size();
        if (limit.isEmpty()) return;
        const bool restoreNormal = window->isMaximized() || window->isFullScreen();
        QSize targetSize = restoreNormal ? window->normalGeometry().size() : window->size();
        if (restoreNormal) {
            window->showNormal();
            if (targetSize.isEmpty() || targetSize == area.size())
                targetSize = QSize(qMin(1100, limit.width()), qMin(760, limit.height()));
        }
        targetSize = targetSize.boundedTo(limit);
        if (targetSize.isEmpty()) targetSize = limit;
        // Maximizing resets the vendor minimum widths to 1006 and 1016.
        const QSize minimum = body->minimumSizeHint().boundedTo(targetSize);
        if (body->minimumSize() != minimum)
            body->setMinimumSize(minimum);
        if (window->minimumSize() != minimum)
            window->setMinimumSize(minimum);
        if (restoreNormal || window->size() != targetSize || !area.contains(window->geometry())) {
            QRect target(window->geometry());
            target.setSize(targetSize.expandedTo(minimum));
            if (restoreNormal || !area.contains(target)) target.moveCenter(area.center());
            window->setGeometry(target);
        }
    }
    static void adjust(QWidget *widget)
    {
        const auto id = widget->objectName();
        if (id == "widgetUser" || id.contains("comment", Qt::CaseInsensitive)
            || widget->inherits("UserInfoForm") || widget->inherits("CommentForm")) {
            widget->setEnabled(false);
            widget->hide();
        } else if (widget->isWindow() && widget->inherits("FramelessWindow")) {
            if (widget->windowTitle() != "VOS Store")
                widget->setWindowTitle("VOS Store");
            if (!widget->isVisible() || widget->property("vosSized").toBool()) return;
            widget->setProperty("vosSized", true);
            if (auto *screen = widget->screen())
                connect(screen, &QScreen::availableGeometryChanged, widget,
                        [widget] { fitWindow(widget); }, Qt::QueuedConnection);
            QTimer::singleShot(0, widget, [widget] { fitWindow(widget); });
        }
    }
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::Resize || event->type() == QEvent::Show ||
            event->type() == QEvent::LayoutRequest) {
            auto *widget = qobject_cast<QWidget *>(obj);
            if (widget && (widget->inherits("SwAppTypeAllW") ||
                           widget->objectName() == "bigImage_label" ||
                           widget->objectName() == "serialAppTitle_label" ||
                           widget->objectName() == "qt_scrollarea_viewport")) {
                for (auto *page = widget; page; page = page->parentWidget()) {
                    if (!page->inherits("SwAppTypeAllW")) continue;
                    if (!page->property("vosCategoryFitPending").toBool()) {
                        page->setProperty("vosCategoryFitPending", true);
                        QTimer::singleShot(0, page, [page] {
                            fitCategory(page);
                            page->setProperty("vosCategoryFitPending", false);
                        });
                    }
                    break;
                }
            }
        }
        if (event->type() == QEvent::Resize || event->type() == QEvent::Show ||
            event->type() == QEvent::LayoutRequest || event->type() == QEvent::ChildAdded) {
            auto *w = qobject_cast<QWidget *>(obj);
            if (w && (w->objectName() == "qt_scrollarea_viewport" ||
                      w->objectName() == "hotText_widget" || w->objectName() == "hotApp_widget" ||
                      w->objectName() == "box_widget" ||
                      w->objectName() == "PublicIconWithAppDetailForm" ||
                      w->inherits("CarouselImageW") || w->inherits("SwHotAppW"))) {
                if (w->inherits("SwHotAppW")) {
                    if (auto *scroll = w->findChild<QScrollArea *>())
                        QTimer::singleShot(0, scroll, [scroll] { fitHome(scroll); });
                }
                for (auto *p = w->parentWidget(); p; p = p->parentWidget()) {
                    auto *scroll = qobject_cast<QScrollArea *>(p);
                    if (!scroll || !scroll->parentWidget() || !scroll->parentWidget()->inherits("SwHotAppW")) continue;
                    QTimer::singleShot(0, scroll, [scroll] { fitHome(scroll); });
                    QTimer::singleShot(100, scroll, [scroll] { fitHome(scroll); });
                    break;
                }
            }
        }
        if ((event->type() == QEvent::WindowStateChange || event->type() == QEvent::Resize ||
             event->type() == QEvent::LayoutRequest || event->type() == QEvent::ScreenChangeInternal)
            && obj->isWidgetType() && obj->inherits("FramelessWindow")) {
            auto *window = static_cast<QWidget *>(obj);
            if (window->property("vosSized").toBool() && !window->property("vosFitPending").toBool()) {
                window->setProperty("vosFitPending", true);
                QTimer::singleShot(0, window, [window] {
                    fitWindow(window);
                    window->setProperty("vosFitPending", false);
                });
            }
        }
        if ((event->type() == QEvent::Show || event->type() == QEvent::WindowTitleChange)
            && obj->isWidgetType())
            adjust(static_cast<QWidget *>(obj));
        return false;
    }
};

void initializeStore()
{
    QTimer::singleShot(0, [] {
        auto *app = qobject_cast<QApplication *>(QCoreApplication::instance());
        if (!app) return;
        app->installEventFilter(new LocalStoreUi(app));
        for (auto *widget : QApplication::allWidgets()) LocalStoreUi::adjust(widget);
    });
}
Q_COREAPP_STARTUP_FUNCTION(initializeStore)

QNetworkRequest routed(QNetworkRequest req)
{
    QUrl url = req.url();
    if (url.host() == "cloudaccount.os.nfschina.com") {
        req.setUrl(QUrl("data:application/json,%7B%7D"));
        return req;
    }
    QString path = url.path();
    if (path.startsWith("/COS_SoftWareCenter/"))
        path.replace(QRegularExpression("/{2,}"), "/");
    while (path.endsWith('/')) path.chop(1);
    if (path.endsWith("/index.php")) path.chop(10);
    if (path.startsWith("/COS_SoftWareCenter/software/comment/") ||
        path == "/COS_SoftWareCenter/software/causer/getUserInfo" ||
        path == "/COS_SoftWareCenter/user/installHistory/getInstallData") {
        // Finish locally, without submitting account or installation data.
        req.setUrl(QUrl("data:application/json,%7B%22success%22%3Afalse%7D"));
        return req;
    }
    if (url.host() != "linux.hocdev.com" || url.scheme() != "https")
        return req;
    QUrlQuery query(url);
    if (query.hasQueryItem("searchName") && !query.hasQueryItem("keyword")) {
        query.addQueryItem("keyword", query.queryItemValue("searchName"));
        url.setQuery(query);
    }
    static const QRegularExpression endpoint(
        R"(^/(?:softcenter-conf-server/getServerConfig|COS_SoftWareCenter/(?:(?:software|category|drive)/[A-Za-z0-9/]+|sendMac_json\.action|(?:db|backupImg)/[0-9]+/cdos))$)");
    if (!endpoint.match(path).hasMatch()) return req;
    url.setPath(path + "/index.php");
    req.setUrl(url);
    return req;
}

QNetworkReply *observe(QNetworkReply *reply)
{
    if (qEnvironmentVariableIsSet("VOS_STORE_DEBUG") && reply->url().host() == "linux.hocdev.com") {
        QObject::connect(reply, &QNetworkReply::finished, reply, [reply] {
            qInfo("VOS HTTP %d %s", reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
                  qPrintable(reply->url().path()));
        });
    }
    return reply;
}

template<class Fn> Fn qt(const char *name)
{
    auto original = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, name));
    if (!original) qFatal("Qt5 network method unavailable: %s", name);
    return original;
}
}

// The upstream client and the system service both derive all SQLite paths
// from applicationDirPath(). Keep the packaged catalogues read-only for users.
void QSqlDatabase::setDatabaseName(const QString &name)
{
    using Fn = void (*)(QSqlDatabase *, const QString &);
    static const auto original = qt<Fn>("_ZN12QSqlDatabase15setDatabaseNameERK7QString");
    const QString base = QCoreApplication::applicationDirPath() + "/";
    QString path = name;
    if (name.startsWith(base)) {
        const QString file = name.mid(base.size());
        if (file == "softwarecenter.db" || file == "drivecenter.db") {
            path = "/var/lib/vos-appstore/" + file;
        } else if (file == "softwarecenter3.db" && !QFileInfo::exists(name)) {
            path = base + "softwarecenter2.db";
        } else if (file == "data/searchlog.db") {
            const auto dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            path = ":memory:";
            if (QDir().mkpath(dir)) {
                const QString filename = dir + "/searchlog.db";
                sqlite3 *db = nullptr;
                if (sqlite3_open(filename.toUtf8().constData(), &db) == SQLITE_OK &&
                    sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS cos_searchlog("
                        "keyword TEXT PRIMARY KEY, modifiedTimestamp INTEGER NOT NULL)",
                        nullptr, nullptr, nullptr) == SQLITE_OK)
                    path = filename;
                sqlite3_close(db);
            }
        } else if (file == "data/comment.db" || file == "data/offlineappcomment.db") {
            path = ":memory:";
        }
    }
    original(this, path);
}

QNetworkReply *QNetworkAccessManager::get(const QNetworkRequest &request)
{
    using Fn = QNetworkReply *(*)(QNetworkAccessManager *, const QNetworkRequest &);
    static const auto original = qt<Fn>("_ZN21QNetworkAccessManager3getERK15QNetworkRequest");
    return observe(original(this, routed(request)));
}

QNetworkReply *QNetworkAccessManager::post(const QNetworkRequest &request, const QByteArray &body)
{
    using Fn = QNetworkReply *(*)(QNetworkAccessManager *, const QNetworkRequest &, const QByteArray &);
    static const auto original = qt<Fn>("_ZN21QNetworkAccessManager4postERK15QNetworkRequestRK10QByteArray");
    return observe(original(this, routed(request), body));
}

QNetworkReply *QNetworkAccessManager::post(const QNetworkRequest &request, QHttpMultiPart *body)
{
    using Fn = QNetworkReply *(*)(QNetworkAccessManager *, const QNetworkRequest &, QHttpMultiPart *);
    static const auto original = qt<Fn>("_ZN21QNetworkAccessManager4postERK15QNetworkRequestP14QHttpMultiPart");
    return observe(original(this, routed(request), body));
}
