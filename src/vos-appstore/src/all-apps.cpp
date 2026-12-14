#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QFile>
#include <QFrame>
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
#include <QPersistentModelIndex>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QMessageBox>
#include <QMenu>
#include <QMouseEvent>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QSizeGrip>
#include <QSet>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QWindow>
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

class CatalogueRow : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    std::function<void(const QModelIndex &)> activate;

    static QRect actionRect(const QRect &row)
    {
        const int right = qMin(row.right(), row.left() + 386);
        return QRect(right - 68, row.center().y() - 18, 60, 20);
    }

    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override
    {
        if (event->type() == QEvent::MouseButtonRelease && activate &&
            !index.data(Qt::UserRole + 3).toString().isEmpty()) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton && actionRect(option.rect).contains(mouse->pos())) {
                activate(index);
                return true;
            }
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        painter->save();
        const bool selected = option.state & QStyle::State_Selected;
        painter->fillRect(option.rect, selected ? QColor("#edf5ff") : QColor("#ffffff"));
        QRect area = option.rect.adjusted(0, 0, -4, -1);
        area.setWidth(qMin(area.width(), 380));
        const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        const int x = area.left() + (icon.isNull() ? 8 : 50);
        const int center = area.center().y() - 8;
        if (!icon.isNull()) icon.paint(painter, QRect(area.left() + 8, center - 16, 32, 32));
        const auto text = index.data(Qt::DisplayRole).toString();
        const auto title = text.section('\n', 0, 0);
        const auto description = text.section('\n', 1);
        const auto action = index.data(Qt::UserRole + 3).toString();
        const int actionSpace = action.isEmpty() ? 0 : 69;
        const bool showStars = index.data(Qt::UserRole + 2).isValid() && area.width() >= 350;
        const int width = qMax(1, area.right() - x - (showStars ? 82 : 6) - actionSpace);
        painter->setFont(option.font);
        painter->setPen(QColor("#272b30"));
        const QFontMetrics metrics(option.font);
        if (description.isEmpty()) {
            painter->drawText(QRect(x, center - metrics.height() / 2, width, metrics.height()), Qt::AlignVCenter,
                              metrics.elidedText(title, Qt::ElideRight, width));
        } else {
            const int top = center - metrics.height();
            painter->drawText(QRect(x, top, width, metrics.height()), Qt::AlignLeft,
                              metrics.elidedText(title, Qt::ElideRight, width));
            painter->setPen(QColor("#737980"));
            painter->drawText(QRect(x, top + 3 + metrics.height(), width, metrics.height()),
                              Qt::AlignLeft, metrics.elidedText(description, Qt::ElideRight, width));
        }
        if (showStars) {
            const double score = qBound(0.0, index.data(Qt::UserRole + 2).toDouble(), 5.0);
            for (int i = 0; i < 5; ++i) {
                const auto name = score >= i + 0.75 ? ":/image/shixing_start.png"
                    : score >= i + 0.25 ? ":/image/ban_shixin_xing.png" : ":/image/kongxin_star.png";
                QIcon(QString::fromLatin1(name)).paint(painter,
                    QRect(area.right() - 76 - actionSpace + i * 13, center - 5, 10, 10));
            }
        }
        if (!action.isEmpty()) {
            const auto button = actionRect(option.rect);
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor("#f0f0f0"));
            painter->drawRoundedRect(button, 13, 13);
            painter->setPen(QColor("#007aff"));
            painter->drawText(button.adjusted(4, 0, -4, 0), Qt::AlignCenter,
                              metrics.elidedText(action, Qt::ElideRight, button.width() - 8));
        }
        painter->setPen(QColor("#e9e9e9"));
        painter->drawLine(area.bottomLeft() - QPoint(0, 13), area.bottomRight() - QPoint(0, 13));
        painter->restore();
    }
};

class SidebarRow : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const bool selected = option.state & QStyle::State_Selected;
        const auto row = option.rect;
        if (selected || (option.state & QStyle::State_MouseOver)) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(selected ? QColor("#007aff") : QColor("#d0dce8"));
            painter->drawRoundedRect(QRect(row.left(), row.center().y() - 16, row.width(), 32), 6, 6);
        }
        const auto iconName = index.data(Qt::UserRole + 1).toString();
        if (!iconName.isEmpty()) {
            const auto suffix = selected && iconName != "task_manager" ? "_sel" : "";
            const QIcon icon(QStringLiteral(":/image/%1_icon%2.png").arg(iconName, QString::fromLatin1(suffix)));
            icon.paint(painter, QRect(row.left() + 12, row.center().y() - 9, 18, 18));
        }
        painter->setFont(option.font);
        painter->setPen(selected ? Qt::white : QColor("#333333"));
        const auto textRect = row.adjusted(38, 0, -5, 0);
        painter->drawText(textRect, Qt::AlignVCenter,
            option.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, textRect.width()));
        painter->restore();
    }
};

class AllApps : public QWidget {
public:
    explicit AllApps(int checkSection = -1) : checkCatalogue(checkSection >= 0)
    {
        setWindowTitle(QStringLiteral("VOS Store"));
        setWindowFlag(Qt::FramelessWindowHint);
        setObjectName("store");
        auto *frame = new QHBoxLayout(this);
        frame->setSizeConstraint(QLayout::SetNoConstraint);
        setMinimumSize(360, 360);
        frame->setContentsMargins(0, 0, 0, 0);
        frame->setSpacing(0);
        auto *sidebar = new QWidget;
        sidebar->setObjectName("left_widget");
        sidebar->setFixedWidth(184);
        auto *sidebarLayout = new QVBoxLayout(sidebar);
        sidebarLayout->setContentsMargins(12, 12, 12, 9);
        sidebarLayout->setSpacing(6);
        auto *brand = new QLabel(windowTitle());
        brand->setObjectName("brand");
        auto *brandRow = new QHBoxLayout;
        auto *brandIcon = new QLabel;
        brandIcon->setPixmap(QPixmap(":/image/left_up_logo-22px.png"));
        brandRow->addWidget(brandIcon);
        brandRow->addWidget(brand, 1);
        sidebarLayout->addLayout(brandRow);
        brand->installEventFilter(this);
        sidebarLayout->addWidget(&navigationList, 1);
        taskButton.setText(label("All Tasks", "Tất cả tác vụ", "所有任务"));
        taskButton.setIcon(QIcon(":/image/task_manager_icon.png"));
        taskButton.setFixedHeight(32);
        taskButton.setStyleSheet(QStringLiteral("text-align: left; padding-left: 12px;"));
        sidebarLayout->addWidget(&taskButton);
        connect(&taskButton, &QPushButton::clicked, this, [this] {
            const QString text = status.text().isEmpty()
                ? label("No tasks in this session", "Chưa có tác vụ trong phiên này", "此会话中没有任务")
                : status.text();
            QMessageBox::information(this, taskButton.text(), text);
        });
        sidebarPanel = sidebar;
        frame->addWidget(sidebar);
        auto *content = new QWidget;
        content->setObjectName("right_body_widget");
        frame->addWidget(content, 1);
        auto *layout = new QVBoxLayout(content);
        layout->setContentsMargins(26, 10, 10, 10);
        layout->setSpacing(10);
        QFile originalStyle(":/qss/my.qss");
        originalStyle.open(QIODevice::ReadOnly);
        setStyleSheet(QString::fromUtf8(originalStyle.readAll()) + QStringLiteral(R"(
            QWidget#store { background: white; color: #242a31; }
            QWidget#sidebar { background: #e9e9e9; }
            QLabel#brand { font-size: 14px; font-weight: bold; padding: 5px 5px 9px; }
            QLabel#sectionHeading { font-size: 18px; font-weight: bold; }
            QListWidget#navigation { background: transparent; border: none; outline: none; }
            QListWidget#catalogue { background: white; border: none; outline: none; }
            QListWidget#catalogue::item { padding: 5px 8px; border-bottom: 1px solid #e9eef4; }
            QListWidget#catalogue::item:selected { background: #e8f1ff; color: #16283f; }
            QLineEdit, QComboBox { background: #f0f3f7; border: 1px solid #e2e8ef; border-radius: 7px; padding: 5px 8px; }
            QPushButton[storeAction="true"] { color: #007aff; background: #f0f0f0; border-radius: 8px; padding: 5px 8px; }
            QPushButton[storeAction="true"]:hover { background: #e8f2ff; }
            QPushButton[storeAction="true"]:disabled { color: #888; }
            QPushButton#menu_pushButton::menu-indicator { image: none; }
        )"));
        heading.setText(label("All Apps", "Tất cả ứng dụng", "所有软件"));
        heading.setObjectName("sectionHeading");
        auto font = heading.font();
        font.setPointSize(18);
        font.setBold(true);
        heading.setFont(font);
        auto *filters = new QHBoxLayout;
        sections.addItem(heading.text());
        sections.addItem(label("Hot Apps", "Ứng dụng phổ biến", "热门应用"));
        sections.addItem(label("All Drivers", "Trình điều khiển", "驱动程序"));
        sections.addItem(label("My Apps", "Ứng dụng của tôi", "我的应用"));
        categories.addItem(heading.text(), QString());
        navigationList.setObjectName("navigation");
        navigationList.setItemDelegate(new SidebarRow(&navigationList));
        navigationList.setMouseTracking(true);
        navigationList.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        navigationList.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        for (const int i : {1, 0, 2, 3}) addNavigationItem(i, navigationList.count());
        navigationList.setCurrentRow(navigationRow(0));
        for (auto *filter : {&sections, &categories}) {
            filter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            filter->setMinimumContentsLength(8);
            filter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        }
        search.setPlaceholderText(label("Search", "Tìm kiếm", "搜索"));
        search.setMaximumWidth(325);
        search.setFixedHeight(30);
        search.addAction(QIcon(":/image/search_icon.png"), QLineEdit::LeadingPosition);
        filters->addWidget(&sections);
        filters->addWidget(&categories);
        categoryGrid = new QGridLayout(&categoryPanel);
        categoryGrid->setContentsMargins(0, 0, 0, 0);
        categoryGrid->setHorizontalSpacing(6);
        categoryGrid->setVerticalSpacing(16);
        categoryGrid->setAlignment(Qt::AlignLeft);
        categoryPanel.setStyleSheet(QStringLiteral(
            "QToolButton { font-size: 13px; padding: 2px 3px; border-radius: 12px; background: #efefef; }"
            "QToolButton:checked { border: 1px solid #007aff; background: #edf6ff; color: #007aff; }"));
        auto *header = new QWidget;
        header->setObjectName("right_head_widget");
        header->installEventFilter(this);
        auto *headerRow = new QHBoxLayout(header);
        headerRow->setContentsMargins(0, 0, 0, 0);
        headerRow->setSpacing(10);
        headerRow->addWidget(&search, 1);
        const auto addControl = [this, headerRow](const char *name, const QString &title, auto action) {
            auto *button = new QPushButton;
            button->setObjectName(QString::fromLatin1(name));
            button->setFixedSize(30, 30);
            button->setAccessibleName(title);
            button->setToolTip(title);
            connect(button, &QPushButton::clicked, this, action);
            headerRow->addWidget(button);
            return button;
        };
        addControl("refresh_pushButton", label("Refresh", "Tải lại", "刷新"), [this] { loadApps(1); });
        headerRow->addStretch();
        auto *menuButton = addControl("menu_pushButton", label("Menu", "Menu", "菜单"), [] {});
        auto *menu = new QMenu(menuButton);
        menu->addAction(label("All Apps", "Tất cả ứng dụng", "所有软件"), this,
                        [this] { sections.setCurrentIndex(0); });
        menu->addAction(label("My Apps", "Ứng dụng của tôi", "我的应用"), this,
                        [this] { sections.setCurrentIndex(3); });
        menuButton->setMenu(menu);
        addControl("min_pushButton", label("Minimize", "Thu nhỏ", "最小化"), [this] { showMinimized(); });
        addControl("max_pushButton", label("Maximize", "Phóng to", "最大化"),
                   [this] { isMaximized() ? showNormal() : showMaximized(); });
        addControl("close_pushButton", label("Close", "Đóng", "关闭"), [this] { close(); });
        layout->addWidget(header);
        layout->addLayout(filters);
        categoryLead.setFixedHeight(0);
        layout->addWidget(&categoryLead);
        layout->addWidget(&categoryPanel);
        categoryRule.setFixedHeight(1);
        categoryRule.setStyleSheet(QStringLiteral("background: #e4e4e4;"));
        layout->addSpacing(4);
        layout->addWidget(&categoryRule);
        addCategoryChip(categories.itemText(0), 0);
        banner.setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        banner.setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        banner.hide();
        layout->addWidget(&banner);
        auto *headingRow = new QHBoxLayout;
        headingRow->addWidget(&heading, 1);
        viewAll.setText(label("View All", "Xem tất cả", "查看全部"));
        viewAll.setFlat(true);
        viewAll.setStyleSheet(QStringLiteral("QPushButton { background: transparent; border: none; color: #007aff; }"));
        viewAll.hide();
        headingRow->addWidget(&viewAll);
        layout->addLayout(headingRow);
        apps.setObjectName("catalogue");
        apps.setIconSize(QSize(32, 32));
        auto *rows = new CatalogueRow(&apps);
        rows->activate = [this](const QModelIndex &index) {
            if (packageJob.state() != QProcess::NotRunning) return;
            apps.setCurrentRow(index.row());
            checkInstalled(true);
        };
        apps.setItemDelegate(rows);
        apps.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        connect(apps.verticalScrollBar(), &QScrollBar::rangeChanged, this, [this] { updatePagination(); });
        connect(apps.verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { updatePagination(); });
        layout->addWidget(&apps, 1);
        auto *actions = new QGridLayout(&actionPanel);
        actions->setContentsMargins(0, 0, 0, 0);
        install.setText(label("Install", "Cài đặt", "安装"));
        open.setText(label("Open", "Mở", "打开"));
        details.setText(label("Details", "Chi tiết", "详情"));
        remove.setText(label("Remove", "Gỡ cài đặt", "卸载"));
        update.setText(label("Update", "Cập nhật", "更新"));
        for (auto *button : {&details, &open, &install, &update, &remove})
            button->setProperty("storeAction", true);
        actions->addWidget(&details, 0, 0);
        actions->addWidget(&open, 0, 1);
        actions->addWidget(&install, 1, 0);
        actions->addWidget(&update, 1, 1);
        actions->addWidget(&remove, 1, 2);
        layout->addWidget(&actionPanel);
        status.setTextFormat(Qt::PlainText);
        status.setWordWrap(true);
        layout->addWidget(&status);
        auto *navigation = new QHBoxLayout(&paginationPanel);
        navigation->setContentsMargins(0, 0, 0, 0);
        previous.setText(label("Previous", "Trang trước", "上一页"));
        next.setText(label("Next", "Trang sau", "下一页"));
        navigation->addStretch();
        navigation->addWidget(&previous);
        navigation->addWidget(&pageLabel);
        navigation->addWidget(&next);
        navigation->addWidget(new QSizeGrip(this));
        layout->addWidget(&paginationPanel);

        debounce.setSingleShot(true);
        debounce.setInterval(300);
        connect(&search, &QLineEdit::textChanged, this, [this] { debounce.start(); });
        connect(&debounce, &QTimer::timeout, this, [this] {
            if (sections.currentIndex() != 0 && sections.currentIndex() != 2 && !search.text().trimmed().isEmpty())
                sections.setCurrentIndex(0);
            else
                loadApps(1);
        });
        connect(&categories, qOverload<int>(&QComboBox::currentIndexChanged),
                this, [this](int index) {
            if (auto *chip = categoryChips.button(index)) chip->setChecked(true);
            debounce.stop();
            loadApps(1);
        });
        connect(&navigationList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
            if (item) sections.setCurrentIndex(item->data(Qt::UserRole).toInt());
        });
        connect(&viewAll, &QPushButton::clicked, this, [this] { sections.setCurrentIndex(0); });
        connect(&sections, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
            debounce.stop();
            if (!navigationList.currentItem() ||
                navigationList.currentItem()->data(Qt::UserRole).toInt() != sections.currentIndex())
                navigationList.setCurrentRow(navigationRow(sections.currentIndex()));
            const bool hot = sections.currentIndex() == 1;
            heading.setText(hot ? label("Popular Apps", "Ứng dụng phổ biến", "热门应用") : sections.currentText());
            fitCategories();
            viewAll.setVisible(hot);
            updatePagination();
            fitBanner();
            if (hot && !checkCatalogue && !bannerRequested) loadBanner();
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
                if (!id.isEmpty()) {
                    const auto title = category.value("title").toString();
                    categories.addItem(title, id);
                    addCategoryChip(title, categories.count() - 1);
                }
            }
        });
        request("software/group/queryAllList", {}, [this](const QJsonValue &result) {
            for (const auto &entry : result.toArray()) {
                const auto group = entry.toObject();
                const auto id = group.value("id").toString();
                const auto translation = group.value("entitle").toString();
                if (!id.isEmpty()) {
                    const auto title = locale.language() == QLocale::Chinese || translation.isEmpty()
                                     ? group.value("title").toString() : translation;
                    sections.addItem(title, id);
                    if (translation == "Must-haves") {
                        mustHavesSection = sections.count() - 1;
                    } else if (translation == "Office") {
                        officeSection = sections.count() - 1;
                    } else if (translation == "Tools") {
                        toolsSection = sections.count() - 1;
                    }
                }
            }
            int row = 1;
            for (const auto section : {mustHavesSection, officeSection, mustHavesSection, officeSection, toolsSection}) {
                if (section >= 0) {
                    addNavigationItem(section, row, row >= 3);
                    ++row;
                }
            }
        });
        if (checkSection < 0)
            sections.setCurrentIndex(1);
        else if (checkSection > 0)
            sections.setCurrentIndex(checkSection);
        else
            loadApps(1);
        fitCategories();
    }

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonPress && windowHandle() &&
            static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton &&
            (object->objectName() == "right_head_widget" || object->objectName() == "brand"))
            return windowHandle()->startSystemMove();
        return QWidget::eventFilter(object, event);
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (!sidebarPanel) return;
        const bool wide = event->size().width() >= 620;
        sidebarPanel->setVisible(wide);
        sections.setVisible(!wide);
        fitCategories();
        fitBanner();
    }

private:
    const QLocale locale = QLocale::system();
    QNetworkAccessManager network;
    QComboBox sections, categories;
    QWidget *sidebarPanel = nullptr;
    QWidget actionPanel, paginationPanel, categoryPanel;
    QWidget categoryLead;
    QFrame categoryRule;
    QPushButton taskButton;
    QButtonGroup categoryChips;
    QGridLayout *categoryGrid = nullptr;
    int categoryColumns = 0;
    int categoryChipWidth = 0;
    int mustHavesSection = -1;
    int officeSection = -1;
    int toolsSection = -1;
    QListWidget navigationList;
    QLineEdit search;
    QListWidget apps;
    QLabel heading, status, pageLabel, banner;
    QPixmap bannerImage;
    QPushButton viewAll;
    bool bannerRequested = false;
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

    int navigationRow(int section) const
    {
        for (int row = 0; row < navigationList.count(); ++row)
            if (navigationList.item(row)->data(Qt::UserRole).toInt() == section) return row;
        return -1;
    }

    void addNavigationItem(int section, int row, bool shortcut = false)
    {
        auto *item = new QListWidgetItem(sections.itemText(section));
        item->setData(Qt::UserRole, section);
        const char *icon = section == 0 ? "all_category" : section == 1 ? "hot_recommend"
            : section == 2 ? "driver" : section == 3 ? "myapp"
            : item->text() == label("Office", "Văn phòng", "办公") ? "office_necessary"
            : "newos_necessary";
        if (!shortcut) item->setData(Qt::UserRole + 1, QString::fromLatin1(icon));
        item->setSizeHint(QSize(0, 45));
        navigationList.insertItem(row, item);
    }

    void addCategoryChip(const QString &title, int index)
    {
        auto *button = new QToolButton(&categoryPanel);
        button->setText(button->fontMetrics().elidedText(title, Qt::ElideRight, 70));
        button->setToolTip(title);
        button->setFixedWidth(78);
        button->setFixedHeight(24);
        button->setCheckable(true);
        categoryChips.addButton(button, index);
        button->setChecked(index == categories.currentIndex());
        connect(button, &QToolButton::clicked, this, [this, index] { categories.setCurrentIndex(index); });
        categoryColumns = 0;
        fitCategories();
    }

    void fitCategories()
    {
        if (!categoryGrid) return;
        const bool wide = width() >= 620;
        const bool all = sections.currentIndex() == 0;
        categories.setVisible(all && !wide);
        categoryPanel.setVisible(all && wide);
        categoryLead.setVisible(all && wide);
        categoryRule.setVisible(all && wide);
        categoryRule.setFixedHeight(1);
        if (!wide || !all) return;
        const int space = width() - sidebarPanel->width() - 36;
        const int columns = qMax((categories.count() + 1) / 2, qMax(1, space / 87));
        const int chipWidth = qBound(48, (space - 6 * (columns - 1)) / columns, 78);
        if (columns == categoryColumns && chipWidth == categoryChipWidth) return;
        categoryColumns = columns;
        categoryChipWidth = chipWidth;
        for (int i = 0; i < categories.count(); ++i) {
            if (auto *button = categoryChips.button(i)) {
                button->setFixedWidth(chipWidth);
                button->ensurePolished();
                button->setText(button->fontMetrics().elidedText(categories.itemText(i), Qt::ElideRight, chipWidth - 8));
                categoryGrid->removeWidget(button);
                categoryGrid->addWidget(button, i / columns, i % columns, Qt::AlignLeft);
            }
        }
    }

    void updatePagination()
    {
        auto *scroll = apps.verticalScrollBar();
        const bool paged = sections.currentIndex() != 1 && sections.currentIndex() != 3;
        paginationPanel.setVisible(paged && scroll->maximum() - scroll->value() <= 2);
    }

    void fitBanner()
    {
        if (sections.currentIndex() != 1 || bannerImage.isNull()) {
            banner.hide();
            return;
        }
        const int available = qMax(1, width() - (width() >= 620 ? sidebarPanel->width() : 0) - 40);
        const auto image = bannerImage.scaled(QSize(available, qMin(250, qMax(80, height() / 3))),
                                             Qt::KeepAspectRatio, Qt::SmoothTransformation);
        banner.setPixmap(image);
        banner.setFixedHeight(image.height());
        banner.show();
    }

    void loadBanner()
    {
        bannerRequested = true;
        request("software/advertise/queryAllList", {}, [this](const QJsonValue &result) {
            const auto banners = result.toArray();
            if (banners.isEmpty()) return;
            const QUrl url(banners.first().toObject().value("img").toString());
            if (url.scheme() != "https" || url.host() != "linux.hocdev.com") return;
            QNetworkRequest req(url);
            req.setTransferTimeout(8000);
            req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
            auto *reply = network.get(req);
            connect(reply, &QNetworkReply::readyRead, this, [reply] {
                if (reply->bytesAvailable() > 4 * 1024 * 1024) reply->abort();
            });
            connect(reply, &QNetworkReply::finished, this, [this, reply] {
                reply->deleteLater();
                if (reply->error() == QNetworkReply::NoError && bannerImage.loadFromData(reply->readAll()))
                    fitBanner();
                else
                    bannerRequested = false;
            });
        });
    }

    void loadIcon(QListWidgetItem *item, const QJsonObject &app, int serial)
    {
        item->setIcon(QIcon::fromTheme(app.value("packageName").toString(),
                                     style()->standardIcon(QStyle::SP_FileIcon)));
        const QUrl url(app.value("iconPath").toString());
        if (checkCatalogue || url.scheme() != "https" || url.host() != "linux.hocdev.com")
            return;
        QNetworkRequest request(url);
        request.setTransferTimeout(8000);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
        const QPersistentModelIndex index(apps.model()->index(apps.row(item), 0));
        auto *reply = network.get(request);
        connect(reply, &QNetworkReply::readyRead, this, [reply] {
            if (reply->bytesAvailable() > 512 * 1024) reply->abort();
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply, index, serial] {
            reply->deleteLater();
            if (serial != generation || !index.isValid() || reply->error() != QNetworkReply::NoError)
                return;
            QPixmap icon;
            if (icon.loadFromData(reply->readAll()))
                apps.item(index.row())->setIcon(QIcon(icon));
        });
    }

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
        actionPanel.setVisible(item != nullptr || packageJob.state() != QProcess::NotRunning);
        const bool ready = packageJob.state() == QProcess::NotRunning && packageStateKnown;
        install.setEnabled(ready && !installed);
        update.setEnabled(ready && installed);
        remove.setEnabled(ready && installed);
        open.setEnabled(ready && installed);
        details.setEnabled(item && !item->data(Qt::UserRole + 1).toString().isEmpty());
    }

    void checkInstalled(bool activate = false)
    {
        const auto name = selectedPackage();
        const int serial = ++selectionGeneration;
        packageStateKnown = false;
        updateActions();
        if (name.isEmpty()) return;

        auto *query = new QProcess(this);
        connect(query, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, query, serial, activate](int code, QProcess::ExitStatus exitStatus) {
            const auto state = query->readAllStandardOutput().trimmed();
            query->deleteLater();
            if (serial != selectionGeneration) return;
            packageStateKnown = exitStatus == QProcess::NormalExit && (code == 0 || code == 1);
            installed = code == 0 && state == "installed";
            if (packageStateKnown) {
                if (auto *item = apps.currentItem()) item->setData(Qt::UserRole + 3, itemAction(installed));
            }
            updateActions();
            if (activate && packageStateKnown && packageJob.state() == QProcess::NotRunning) {
                if (installed) openPackage();
                else changePackage("install");
            }
        });
        connect(query, &QProcess::errorOccurred, query, [query](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) query->deleteLater();
        });
        query->start("/usr/bin/dpkg-query", {"-W", "-f=${db:Status-Status}", "--", name});
    }

    QString itemAction(bool installedPackage) const
    {
        return installedPackage ? label("Open", "Mở", "打开") : label("Install", "Cài đặt", "安装");
    }

    void loadRowActions(int serial)
    {
        if (checkCatalogue) return;
        auto *query = new QProcess(this);
        connect(query, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                this, [this, query, serial](int code, QProcess::ExitStatus exitStatus) {
            const auto output = query->readAllStandardOutput().split('\n');
            query->deleteLater();
            if (serial != generation || code != 0 || exitStatus != QProcess::NormalExit) return;
            QSet<QString> installedPackages;
            for (const auto &line : output) {
                const auto fields = line.split('\t');
                if (fields.size() == 2 && fields[1] == "installed")
                    installedPackages.insert(QString::fromUtf8(fields[0]));
            }
            for (int row = 0; row < apps.count(); ++row) {
                auto *item = apps.item(row);
                const auto name = item->data(Qt::UserRole).toString();
                if (validPackage(name)) item->setData(Qt::UserRole + 3, itemAction(installedPackages.contains(name)));
            }
        });
        connect(query, &QProcess::errorOccurred, query, [query](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) query->deleteLater();
        });
        query->start("/usr/bin/dpkg-query", {"-W", "-f=${Package}\\t${db:Status-Status}\\n"});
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
                if (app.value("score").isDouble() || app.value("score").isString())
                    item->setData(Qt::UserRole + 2, app.value("score").toVariant().toDouble());
                item->setSizeHint(QSize(0, hot ? 62 : 84));
                loadIcon(item, app, serial);
            }
            status.setText(apps.count() ? QString() :
                           label("No applications found", "Không tìm thấy ứng dụng", "未找到应用"));
            loadRowActions(serial);
            pageLabel.setText(QStringLiteral("%1 / %2").arg(page).arg(pages));
            previous.setEnabled(page > 1);
            next.setEnabled(page < pages);
            updatePagination();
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
