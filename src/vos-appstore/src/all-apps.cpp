#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QFile>
#include <QCheckBox>
#include <QDir>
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
#include <QPainterPath>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QDialog>
#include <QMenu>
#include <QMouseEvent>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScreen>
#include <QSettings>
#include <QScrollBar>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyleOptionButton>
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
    std::function<void(const QModelIndex &)> openDetails;
    std::function<void()> toggleDownload;

    static QRect actionRect(const QRect &row, bool catalogue)
    {
        const int right = qMin(row.right(), row.left() + 386);
        return QRect(right - (catalogue ? 78 : 68), row.center().y() - 18, 60, 20);
    }

    static QRect taskButtonRect(const QRect &row, const QModelIndex &index)
    {
        if (!index.data(Qt::UserRole + 5).toString().isEmpty())
            return QRect(row.right() - 24, row.center().y() - 10, 20, 20);
        const auto action = actionRect(row, index.data(Qt::UserRole + 10).toInt() == 3 ||
                                           index.data(Qt::UserRole + 8).toBool());
        return QRect(action.right() - 19, action.top(), 20, 20);
    }

    static void paintTask(QPainter *painter, const QStyleOptionViewItem &option,
                          const QModelIndex &index)
    {
        const auto button = taskButtonRect(option.rect, index);
        const int state = index.data(Qt::UserRole + 13).toInt();
        const int percent = index.data(Qt::UserRole + 14).toInt();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setFont(option.font);
        if (state) {
            const auto speed = index.data(Qt::UserRole + 15).toDouble();
            const auto rate = speed >= 1024 * 1024
                ? QStringLiteral("%1 MiB/s").arg(speed / (1024 * 1024), 0, 'f', 1)
                : QStringLiteral("%1 KiB/s").arg(speed / 1024, 0, 'f', 1);
            painter->setPen(QColor("#007aff"));
            painter->setBrush(QColor("#f0f5ff"));
            painter->drawEllipse(button.adjusted(1, 1, -1, -1));
            painter->drawText(button, Qt::AlignCenter,
                              state == 2 ? QStringLiteral("▶") : QStringLiteral("Ⅱ"));
            painter->setPen(QColor("#515963"));
            painter->drawText(QRect(button.left() - 134, button.top(), 128, button.height()),
                              Qt::AlignRight | Qt::AlignVCenter,
                              QStringLiteral("%1% · %2").arg(percent).arg(rate));
            return;
        }
        const auto ring = button.adjusted(1, 1, -1, -1);
        if (percent == 100) {
            painter->setPen(QColor("#515963"));
            painter->drawText(QRect(button.left() - 52, button.top(), 46, button.height()),
                              Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("100%"));
        }
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(QColor("#d9e7fa"), 2));
        painter->drawEllipse(ring);
        painter->setPen(QPen(QColor("#007aff"), 2, Qt::SolidLine, Qt::RoundCap));
        painter->drawArc(ring, index.data(Qt::UserRole + 12).toInt() * 16, 105 * 16);
    }

    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override
    {
        if (event->type() == QEvent::MouseButtonRelease) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() != Qt::LeftButton) return false;
            if (index.data(Qt::CheckStateRole).isValid() &&
                QRect(option.rect.left(), option.rect.top(), 26, option.rect.height()).contains(mouse->pos())) {
                return model->setData(index, index.data(Qt::CheckStateRole).toInt() == Qt::Checked
                    ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
            }
            if (index.data(Qt::UserRole + 11).toBool() &&
                taskButtonRect(option.rect, index).contains(mouse->pos())) {
                if (toggleDownload && index.data(Qt::UserRole + 13).toInt()) toggleDownload();
                return true;
            }
            if (activate && (index.data(Qt::UserRole + 11).toBool() ||
                             !index.data(Qt::UserRole + 3).toString().isEmpty()) &&
                actionRect(option.rect, index.data(Qt::UserRole + 10).toInt() == 3 ||
                                        index.data(Qt::UserRole + 8).toBool()).contains(mouse->pos())) {
                if (index.data(Qt::UserRole + 11).toBool()) {
                    return true;
                }
                activate(index);
                return true;
            }
            if (openDetails && (!index.data(Qt::UserRole + 1).toString().isEmpty() ||
                                !index.data(Qt::UserRole + 5).toString().isEmpty())) {
                openDetails(index);
                return true;
            }
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        if (!(index.flags() & Qt::ItemIsSelectable)) {
            painter->fillRect(option.rect, Qt::white);
            return;
        }
        painter->save();
        painter->fillRect(option.rect, Qt::white);
        QRect area = option.rect.adjusted(0, 0, -4, -1);
        const bool driver = index.data(Qt::UserRole + 8).toBool();
        if (!driver) area.setWidth(qMin(area.width(), 380));
        const int separatorStyle = index.data(Qt::UserRole + 10).toInt();
        const bool catalogue = separatorStyle == 3;
        const int dividerY = area.bottom() - (catalogue ? 21 : 13);
        const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        const bool groupCheckbox = index.data(Qt::CheckStateRole).isValid() &&
                                   index.data(Qt::UserRole + 5).toString().isEmpty();
        const int inset = groupCheckbox ? 26 : 0;
        const int x = area.left() + inset + (icon.isNull() ? 8 : 50);
        const int center = area.center().y() - 8;
        if (groupCheckbox) {
            QStyleOptionButton check;
            check.rect = QRect(area.left() + 5, center - 8, 16, 16);
            check.state = QStyle::State_Enabled | (index.data(Qt::CheckStateRole).toInt() == Qt::Checked
                ? QStyle::State_On : QStyle::State_Off);
            QApplication::style()->drawPrimitive(QStyle::PE_IndicatorCheckBox, &check, painter);
        }
        if (!icon.isNull() && (groupCheckbox || !index.data(Qt::CheckStateRole).isValid()))
            icon.paint(painter, QRect(area.left() + inset, center - 16, 32, 32));
        const auto text = index.data(Qt::DisplayRole).toString();
        const auto title = text.section('\n', 0, 0);
        const auto description = text.section('\n', 1);
        const auto action = !driver || (option.state & (QStyle::State_MouseOver | QStyle::State_Selected))
                          ? index.data(Qt::UserRole + 3).toString() : QString();
        const auto installedVersion = index.data(Qt::UserRole + 5).toString();
        const bool busy = index.data(Qt::UserRole + 11).toBool();
        const bool downloading = busy && index.data(Qt::UserRole + 13).toInt();
        if (!installedVersion.isEmpty()) {
            const auto row = option.rect;
            if (index.data(Qt::CheckStateRole).isValid()) {
                QStyleOptionButton check;
                check.rect = QRect(row.left() + 8, row.center().y() - 8, 16, 16);
                check.state = QStyle::State_Enabled | (index.data(Qt::CheckStateRole).toInt() == Qt::Checked
                    ? QStyle::State_On : QStyle::State_Off);
                QApplication::style()->drawPrimitive(QStyle::PE_IndicatorCheckBox, &check, painter);
                if (!icon.isNull()) icon.paint(painter, QRect(row.left() + 39, row.center().y() - 16, 32, 32));
            }
            const int versionX = row.right() - 112;
            const int sizeX = versionX - 83;
            const int textX = row.left() + 83;
            painter->setFont(option.font);
            painter->setPen(QColor("#333333"));
            const int nameWidth = qMax(1, sizeX - textX - 6);
            const auto text = index.data(Qt::DisplayRole).toString();
            painter->drawText(QRect(textX, row.top() + 8, nameWidth, 20),
                              Qt::AlignVCenter, option.fontMetrics.elidedText(text.section('\n', 0, 0), Qt::ElideRight, nameWidth));
            painter->setPen(QColor("#888888"));
            painter->drawText(QRect(textX, row.top() + 28, nameWidth, 20),
                              Qt::AlignVCenter, option.fontMetrics.elidedText(text.section('\n', 1), Qt::ElideRight, nameWidth));
            if (busy) {
                paintTask(painter, option, index);
            } else {
                painter->drawText(QRect(sizeX, row.top(), 80, row.height()), Qt::AlignVCenter,
                              index.data(Qt::UserRole + 6).toString());
                painter->drawText(QRect(versionX, row.top(), 108, row.height()), Qt::AlignVCenter,
                              option.fontMetrics.elidedText(installedVersion, Qt::ElideRight, 108));
            }
            painter->setPen(QColor("#e5e5e5"));
            painter->drawLine(row.bottomLeft(), row.bottomRight());
            painter->restore();
            return;
        }
        const int actionSpace = busy || !action.isEmpty() ? 69 : 0;
        const bool showStars = !downloading && index.data(Qt::UserRole + 2).isValid() && area.width() >= 350;
        const int textRight = downloading ? taskButtonRect(option.rect, index).left() - 140
                                          : area.right() - (showStars ? 82 : 6) - actionSpace;
        const int width = qMax(1, textRight - x);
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
                    QRect(area.right() - 76 - actionSpace - (catalogue ? 10 : 0) + i * 13, center - 5, 10, 10));
            }
        }
        if (busy) {
            paintTask(painter, option, index);
        } else if (!action.isEmpty()) {
            const auto button = actionRect(option.rect, catalogue || driver);
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor("#f0f0f0"));
            painter->drawRoundedRect(button, 13, 13);
            painter->setPen(QColor("#007aff"));
            painter->drawText(button.adjusted(4, 0, -4, 0), Qt::AlignCenter,
                              metrics.elidedText(action, Qt::ElideRight, button.width() - 8));
        }
        if (separatorStyle != 2) {
            const int left = separatorStyle == 1 || catalogue || driver ? x : area.left();
            painter->fillRect(left, dividerY, qMax(0, area.right() - left + 1), 1, QColor("#e5e5e5"));
        }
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
        setAttribute(Qt::WA_TranslucentBackground);
        setObjectName("store");
        auto *frame = new QHBoxLayout(this);
        frame->setSizeConstraint(QLayout::SetNoConstraint);
        setMinimumSize(360, 360);
        frame->setContentsMargins(resizeMargin, resizeMargin, resizeMargin, resizeMargin);
        setMouseTracking(true);
        frame->setSpacing(0);
        auto *sidebar = new QWidget;
        sidebar->setObjectName("left_widget");
        sidebar->setCursor(Qt::ArrowCursor);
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
        sidebarLayout->addSpacing(12);
        sidebarLayout->addWidget(&taskButton);
        connect(&taskButton, &QPushButton::clicked, this, [this] {
            if (!taskDrawer) createTaskDrawer();
            taskDrawer->setVisible(!taskDrawer->isVisible());
            if (taskDrawer->isVisible()) {
                positionTaskDrawer();
                taskDrawer->raise();
                refreshTasks();
            }
        });
        sidebarPanel = sidebar;
        frame->addWidget(sidebar);
        auto *content = new QWidget;
        content->setObjectName("right_body_widget");
        content->setCursor(Qt::ArrowCursor);
        frame->addWidget(content, 1);
        auto *layout = new QVBoxLayout(content);
        layout->setContentsMargins(26, 10, 10, 10);
        layout->setSpacing(10);
        QFile originalStyle(":/qss/my.qss");
        originalStyle.open(QIODevice::ReadOnly);
        setStyleSheet(QString::fromUtf8(originalStyle.readAll()) + QStringLiteral(R"(
            QWidget#store, QWidget#left_widget, QWidget#right_body_widget { background: transparent; }
            QLabel#brand { font-size: 14px; font-weight: bold; padding: 5px 5px 9px; }
            QLabel#sectionHeading { font-size: 18px; font-weight: bold; }
            QListWidget#navigation { background: transparent; border: none; outline: none; }
            QListWidget#catalogue { background: white; border: none; outline: none; }
            QListWidget#catalogue::item { padding: 0; border: none; }
            QListWidget#catalogue::item:selected { background: #e8f1ff; color: #16283f; }
            QLineEdit, QComboBox { background: #f0f3f7; border: 1px solid #e2e8ef; border-radius: 7px; padding: 5px 8px; }
            QLineEdit#search_lineEdit { background: #f2f2f2; border: none; border-radius: 6px; padding: 0 8px 0 6px; color: #333; }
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
        navigationList.viewport()->installEventFilter(this);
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
        search.setObjectName("search_lineEdit");
        search.setMaximumWidth(325);
        search.setFixedHeight(30);
        auto *searchBox = new QWidget;
        searchBox->setObjectName("sercher_widget");
        searchBox->setMinimumWidth(0);
        searchBox->setMaximumWidth(325);
        searchBox->setStyleSheet(QStringLiteral("QWidget#sercher_widget { min-width: 0px; }"));
        auto *searchRow = new QHBoxLayout(searchBox);
        searchRow->setContentsMargins(8, 0, 0, 0);
        searchRow->setSpacing(4);
        auto *searchButton = new QPushButton;
        searchButton->setObjectName("search_pushButton");
        searchButton->setFixedSize(16, 16);
        searchButton->setAccessibleName(search.placeholderText());
        connect(searchButton, &QPushButton::clicked, &search, [this] { search.setFocus(); });
        searchRow->addWidget(searchButton);
        searchRow->addWidget(&search, 1);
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
        backButton.setText(QStringLiteral("‹"));
        backButton.setFixedSize(26, 30);
        backButton.setAccessibleName(label("Back", "Quay lại", "返回"));
        backButton.hide();
        connect(&backButton, &QPushButton::clicked, this, [this] { closeDetails(); });
        headerRow->addWidget(&backButton);
        headerRow->addWidget(searchBox, 1);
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
        headerRow->addSpacing(5);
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
        maximizeButton = addControl("max_pushButton", label("Maximize", "Phóng to", "最大化"),
                   [this] {
            startupGeometry = {};
            isMaximized() ? showNormal() : showMaximized();
        });
        addControl("close_pushButton", label("Close", "Đóng", "关闭"), [this] { close(); });
        layout->addWidget(header);
        layout->addWidget(&pagesStack, 1);
        auto *cataloguePage = new QWidget;
        pagesStack.addWidget(cataloguePage);
        pagesStack.addWidget(&detailPage);
        detailPage.setWidgetResizable(true);
        detailPage.setFrameShape(QFrame::NoFrame);
        detailPage.setStyleSheet("QScrollArea { background: white; border: none; }");
        detailPage.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        layout = new QVBoxLayout(cataloguePage);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(10);
        layout->addLayout(filters);
        categoryLead.setFixedHeight(0);
        layout->addWidget(&categoryLead);
        layout->addWidget(&categoryPanel);
        driverGrid = new QGridLayout(&driverPanel);
        driverGrid->setContentsMargins(0, 0, 0, 0);
        driverGrid->setSpacing(8);
        driverGrid->setAlignment(Qt::AlignLeft);
        driverPanel.setStyleSheet(
            "QToolButton { font-size: 13px; padding: 2px 3px; border-radius: 12px; background: #efefef; }"
            "QToolButton:checked { border: 1px solid #007aff; background: #edf6ff; color: #007aff; }");
        driverPanel.hide();
        layout->addWidget(&driverPanel);
        categoryRule.setFixedHeight(1);
        categoryRule.setStyleSheet(QStringLiteral("background: #e4e4e4;"));
        layout->addSpacing(4);
        layout->addWidget(&categoryRule);
        addCategoryChip(categories.itemText(0), 0);
        auto *headingRow = new QHBoxLayout;
        headingRow->addWidget(&heading);
        driverTotal.setStyleSheet("color: #888;");
        driverTotal.hide();
        headingRow->addWidget(&driverTotal);
        headingRow->addStretch(1);
        backToHot.setText(label("Back to Hot Apps", "Về ứng dụng phổ biến", "返回热门应用"));
        backToHot.hide();
        headingRow->addWidget(&backToHot);
        layout->addLayout(headingRow);
        auto *myLayout = new QVBoxLayout(&myHeader);
        myLayout->setContentsMargins(0, 0, 0, 0);
        auto *tabs = new QHBoxLayout;
        auto addTab = [this](QHBoxLayout *row, QButtonGroup *group, const QString &text, int id) {
            auto *tab = new QPushButton(text);
            tab->setCheckable(true);
            tab->setStyleSheet("QPushButton { padding: 5px 9px; font-weight: bold; }"
                               "QPushButton:checked { color: #007aff; border-bottom: 2px solid #007aff; }");
            group->addButton(tab, id);
            tab->setChecked(id == 0);
            row->addWidget(tab);
            connect(tab, &QPushButton::clicked, this, [this] { loadApps(1); });
        };
        addTab(tabs, &myKinds, label("Apps", "Ứng dụng", "应用"), 0);
        addTab(tabs, &myKinds, label("Drivers", "Trình điều khiển", "驱动程序"), 1);
        tabs->addStretch();
        myLayout->addLayout(tabs);
        auto *installedRow = new QHBoxLayout;
        addTab(installedRow, &myModes, label("Installed", "Đã cài", "已安装"), 0);
        addTab(installedRow, &myModes, label("Update", "Cập nhật", "更新"), 1);
        installedRow->addWidget(&myTotal);
        installedRow->addStretch();
        myLayout->addLayout(installedRow);
        auto *columns = new QHBoxLayout;
        columns->setContentsMargins(8, 0, 0, 0);
        columns->addWidget(&selectMyPage);
        columns->addSpacing(52);
        selectMyPage.setAccessibleName(label("Select page", "Chọn cả trang", "选择本页"));
        connect(&selectMyPage, &QCheckBox::clicked, this, [this](bool checked) {
            for (int i = 0; i < apps.count(); ++i)
                apps.item(i)->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
        });
        connect(&apps, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
            const auto key = item->data(Qt::UserRole + 9).toString();
            if (!key.isEmpty()) {
                if (item->checkState() == Qt::Checked) checkedGroupApps.insert(key);
                else checkedGroupApps.remove(key);
            }
            if (sections.currentIndex() != 3) return;
            bool all = apps.count() != 0;
            for (int i = 0; i < apps.count(); ++i) all &= apps.item(i)->checkState() == Qt::Checked;
            selectMyPage.setChecked(all);
            updateActions();
        });
        columns->addWidget(new QLabel(label("Name", "Tên", "名称")), 1);
        auto *sizeTitle = new QLabel(label("Size", "Dung lượng", "大小"));
        sizeTitle->setFixedWidth(83);
        columns->addWidget(sizeTitle);
        auto *versionTitle = new QLabel(label("Version", "Phiên bản", "版本"));
        versionTitle->setFixedWidth(112);
        columns->addWidget(versionTitle);
        auto *columnBar = new QWidget;
        columnBar->setStyleSheet("background: #f6f6f6;");
        columnBar->setLayout(columns);
        columnBar->setFixedHeight(30);
        myLayout->addWidget(columnBar);
        myHeader.hide();
        layout->addWidget(&myHeader);
        apps.setObjectName("catalogue");
        apps.setIconSize(QSize(32, 32));
        apps.setMouseTracking(true);
        auto *rows = new CatalogueRow(&apps);
        rows->toggleDownload = [this] {
            if (downloadState != 0 && !downloadCommandPending) {
                downloadCommandPending = true;
                packageJob.write(downloadState == 2 ? "resume\n" : "pause\n");
            }
        };
        rows->activate = [this](const QModelIndex &index) {
            if (packageJob.state() != QProcess::NotRunning) return;
            apps.setCurrentRow(index.row());
            checkInstalled(true);
        };
        rows->openDetails = [this](const QModelIndex &index) {
            apps.setCurrentRow(index.row());
            showDetails();
        };
        apps.setItemDelegate(rows);
        apps.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        apps.setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        apps.viewport()->installEventFilter(this);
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
        status.hide();
        layout->addWidget(&status);
        auto *navigation = new QHBoxLayout(&paginationPanel);
        navigation->setContentsMargins(0, 0, 0, 0);
        previous.setText(label("Previous", "Trang trước", "上一页"));
        next.setText(label("Next", "Trang sau", "下一页"));
        navigation->addStretch();
        navigation->addWidget(&previous);
        navigation->addWidget(&pageLabel);
        navigation->addWidget(&next);
        groupPages = new QWidget;
        auto *groupPageLayout = new QHBoxLayout(groupPages);
        groupPageLayout->setContentsMargins(0, 0, 0, 0);
        groupPageLayout->setSpacing(4);
        navigation->addWidget(groupPages);
        groupPages->hide();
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
        connect(&navigationList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
            if (item->data(Qt::UserRole).toInt() == 1 && hotPage != HotPage::Overview)
                showHotPage(HotPage::Overview);
        });
        connect(&backToHot, &QPushButton::clicked, this, [this] { showHotPage(HotPage::Overview); });
        connect(&sections, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
            closeDetails();
            debounce.stop();
            if (!navigationList.currentItem() ||
                navigationList.currentItem()->data(Qt::UserRole).toInt() != sections.currentIndex())
                navigationList.setCurrentRow(navigationRow(sections.currentIndex()));
            const bool hot = sections.currentIndex() == 1;
            heading.setText(hot ? label("Popular Apps", "Ứng dụng phổ biến", "热门应用") : sections.currentText());
            hotPage = HotPage::Overview;
            heading.setVisible(!hot && !featuredGroup());
            myHeader.setVisible(sections.currentIndex() == 3);
            if (sections.currentIndex() == 3) heading.hide();
            backToHot.hide();
            fitCategories();
            updatePagination();
            fitBanner();
            if (hot && !checkCatalogue && !bannerRequested) loadBanner();
            loadApps(1);
        });
        connect(&previous, &QPushButton::clicked, this, [this] { loadApps(page - 1); });
        connect(&next, &QPushButton::clicked, this, [this] { loadApps(page + 1); });
        connect(&apps, &QListWidget::currentItemChanged, this, [this] { checkInstalled(); });
        connect(&apps, &QListWidget::itemActivated, this, [this] {
            if (pagesStack.currentIndex() == 0) showDetails();
        });
        connect(&details, &QPushButton::clicked, this, [this] { showDetails(); });
        connect(&open, &QPushButton::clicked, this, [this] { openPackage(); });
        connect(&install, &QPushButton::clicked, this, [this] { changePackage("install"); });
        connect(&update, &QPushButton::clicked, this, [this] { changePackage("update"); });
        connect(&remove, &QPushButton::clicked, this, [this] { changePackage("remove"); });
        connect(&taskAnimation, &QTimer::timeout, this, [this] {
            taskAngle = (taskAngle - 24 + 360) % 360;
            refreshActiveRows();
        });
        connect(&packageJob, &QProcess::readyRead, this, [this] { readTaskProgress(); });
        connect(&packageJob, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                this, [this](int code, QProcess::ExitStatus exitStatus) {
            if (!activeTask.isEmpty() && exitStatus == QProcess::NormalExit && code == 0)
                completedTasks.prepend(activeTask);
            const auto finishedTask = activeTask;
            readTaskProgress();
            downloadState = 0;
            activeTask.clear();
            refreshActiveRows();
            refreshTasks();
            checkInstalled();
            if (exitStatus == QProcess::NormalExit && code == 0) {
                if (!downloadCountId.isEmpty()) {
                    QUrlQuery query;
                    query.addQueryItem(downloadCountIsDriver ? "driveId" : "softwareId", downloadCountId);
                    request(downloadCountIsDriver ? "drive/driveInfo/updateDownloadCount" : "software/updateDownloadCount",
                            query, [](const QJsonValue &) {}, false);
                }
                setStatus({});
                if (sections.currentIndex() == 3) loadApps(1);
                else loadRowActions(generation);
            } else if (exitStatus != QProcess::NormalExit || code != 126) {
                reportPackageError(finishedTask);
            }
            downloadCountId.clear();
        });
        connect(&packageJob, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                const auto failedTask = activeTask;
                activeTask.clear();
                downloadCountId.clear();
                refreshActiveRows();
                refreshTasks();
                updateActions();
                reportPackageError(failedTask);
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
        request("drive/driveCategory/queryAllList", {}, [this](const QJsonValue &result) {
            for (const auto &entry : result.toArray()) {
                const auto category = entry.toObject();
                const auto id = category.value("id").toString();
                if (id.isEmpty()) continue;
                const auto translated = category.value("entitle").toString();
                const auto title = locale.language() != QLocale::Chinese && !translated.isEmpty()
                    ? translated : category.value("title").toString(category.value("name").toString());
                auto *button = new QToolButton(&driverPanel);
                button->setCursor(Qt::PointingHandCursor);
                button->setText(title);
                button->setToolTip(title);
                button->setCheckable(true);
                button->setFixedSize(100, 24);
                driverChips.addButton(button, driverChips.buttons().size());
                if (driverCategory.isEmpty()) {
                    driverCategory = id;
                    driverCategoryTitle = title;
                    button->setChecked(true);
                }
                connect(button, &QToolButton::clicked, this, [this, id, title] {
                    driverCategory = id;
                    driverCategoryTitle = title;
                    loadApps(1);
                });
            }
            fitCategories();
            if (!checkCatalogue && sections.currentIndex() == 2 && !driverCategory.isEmpty()) loadApps(1);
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
                    sections.setItemData(sections.count() - 1, group.value("image").toString(), Qt::UserRole + 1);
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
        for (auto *button : findChildren<QAbstractButton *>()) button->setCursor(Qt::PointingHandCursor);
        if (checkSection < 0)
            sections.setCurrentIndex(1);
        else if (checkSection > 0)
            sections.setCurrentIndex(checkSection);
        else
            loadApps(1);
        fitCategories();
    }

    ~AllApps() override
    {
        apps.viewport()->removeEventFilter(this);
        navigationList.viewport()->removeEventFilter(this);
        for (auto *child : findChildren<QObject *>()) QObject::disconnect(child, nullptr, this, nullptr);
    }

    void openInNormalWindow(const QRect &geometry)
    {
        startupGeometry = geometry;
        setGeometry(geometry);
        showNormal();
        QTimer::singleShot(1500, this, [this] { startupGeometry = {}; });
    }

protected:
    void changeEvent(QEvent *event) override
    {
        QWidget::changeEvent(event);
        if (event->type() != QEvent::WindowStateChange || !maximizeButton) return;
        resizeEdges = {};
        unsetCursor();
        const int margin = isMaximized() || isFullScreen() ? 0 : resizeMargin;
        layout()->setContentsMargins(margin, margin, margin, margin);
        if (startupGeometry.isValid() && (isMaximized() || isFullScreen())) {
            QTimer::singleShot(0, this, [this] {
                if (!startupGeometry.isValid() || (!isMaximized() && !isFullScreen())) return;
                showNormal();
                setGeometry(startupGeometry);
            });
        }
        QWidget::update();
        const bool restored = !isMaximized();
        const auto title = restored ? label("Maximize", "Phóng to", "最大化")
                                    : label("Restore", "Khôi phục", "还原");
        maximizeButton->setToolTip(title);
        maximizeButton->setAccessibleName(title);
        maximizeButton->setStyleSheet(restored ? QString() : QStringLiteral(
            "QPushButton { background: url(:/image/new_max_restore.svg) center no-repeat; }"
            "QPushButton:hover { background-color: #eaeaea; border-radius: 6px; }"
            "QPushButton:pressed { background-color: #cacaca; }"));
    }
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == navigationList.viewport()) {
            if (event->type() == QEvent::MouseMove) {
                const auto point = static_cast<QMouseEvent *>(event)->pos();
                if (navigationList.itemAt(point)) navigationList.viewport()->setCursor(Qt::PointingHandCursor);
                else navigationList.viewport()->unsetCursor();
            } else if (event->type() == QEvent::Leave) {
                navigationList.viewport()->unsetCursor();
            }
        }
        if (object == apps.viewport() && event->type() == QEvent::MouseMove) {
            const auto point = static_cast<QMouseEvent *>(event)->pos();
            const auto index = apps.indexAt(point);
            const auto row = apps.visualRect(index);
            const bool action = index.data(Qt::UserRole + 11).toBool()
                ? index.data(Qt::UserRole + 13).toInt() && CatalogueRow::taskButtonRect(row, index).contains(point)
                : !index.data(Qt::UserRole + 3).toString().isEmpty() &&
                    CatalogueRow::actionRect(row, index.data(Qt::UserRole + 10).toInt() == 3 ||
                        index.data(Qt::UserRole + 8).toBool()).contains(point);
            if (action) apps.viewport()->setCursor(Qt::PointingHandCursor);
            else apps.viewport()->unsetCursor();
        }
        if (taskDrawer && object == taskDragBar) {
            if (event->type() == QEvent::MouseButtonPress) {
                auto *mouse = static_cast<QMouseEvent *>(event);
                if (mouse->button() == Qt::LeftButton) {
                    taskDragOffset = mapFromGlobal(mouse->globalPos()) - taskDrawer->pos();
                    return true;
                }
            } else if (event->type() == QEvent::MouseMove) {
                auto *mouse = static_cast<QMouseEvent *>(event);
                if (mouse->buttons() & Qt::LeftButton) {
                    taskPosition = mapFromGlobal(mouse->globalPos()) - taskDragOffset;
                    positionTaskDrawer();
                    return true;
                }
            }
        }
        if (object == apps.viewport() && event->type() == QEvent::Resize && (hotBanner || groupBanner))
            QTimer::singleShot(0, this, [this] { fitBanner(); });
        if ((object->objectName() == "right_head_widget" || object->objectName() == "brand") &&
            handleWindowDrag(event)) return true;
        return QWidget::eventFilter(object, event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        const auto edges = windowEdgesAt(event->pos());
        if (edges && event->button() == Qt::LeftButton) {
            startupGeometry = {};
            if (!windowHandle() || !windowHandle()->startSystemResize(edges)) {
                resizeEdges = edges;
                resizeOrigin = event->globalPos();
                resizeGeometry = geometry();
            }
            event->accept();
            return;
        }
        if (event->pos().y() >= 48 || !handleWindowDrag(event))
            QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (resizeEdges && (event->buttons() & Qt::LeftButton)) {
            const auto delta = event->globalPos() - resizeOrigin;
            QRect bounds = resizeGeometry;
            if (resizeEdges.testFlag(Qt::LeftEdge))
                bounds.setLeft(qMin(bounds.left() + delta.x(), bounds.right() - minimumWidth() + 1));
            if (resizeEdges.testFlag(Qt::RightEdge))
                bounds.setRight(qMax(bounds.right() + delta.x(), bounds.left() + minimumWidth() - 1));
            if (resizeEdges.testFlag(Qt::TopEdge))
                bounds.setTop(qMin(bounds.top() + delta.y(), bounds.bottom() - minimumHeight() + 1));
            if (resizeEdges.testFlag(Qt::BottomEdge))
                bounds.setBottom(qMax(bounds.bottom() + delta.y(), bounds.top() + minimumHeight() - 1));
            setGeometry(bounds);
            event->accept();
            return;
        }
        resizeEdges = {};
        if (handleWindowDrag(event)) return;
        updateResizeCursor(windowEdgesAt(event->pos()));
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (resizeEdges && event->button() == Qt::LeftButton) {
            resizeEdges = {};
            updateResizeCursor(windowEdgesAt(mapFromGlobal(event->globalPos())));
            event->accept();
            return;
        }
        if (!handleWindowDrag(event)) QWidget::mouseReleaseEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        unsetCursor();
        QWidget::leaveEvent(event);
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
        positionTaskDrawer();
        positionTaskNotice();
    }

private:
    static constexpr int resizeMargin = 6;
    static constexpr int resizeCorner = 14;
    Qt::Edges resizeEdges;
    QPoint resizeOrigin;
    QRect resizeGeometry;
    bool draggingWindow = false;
    QPoint dragOffset;

    Qt::Edges windowEdgesAt(const QPoint &point) const
    {
        if (isMaximized() || isFullScreen() || !rect().contains(point)) return {};
        const int left = point.x();
        const int right = width() - 1 - point.x();
        const int top = point.y();
        const int bottom = height() - 1 - point.y();
        const bool horizontal = top < resizeMargin || bottom < resizeMargin;
        const bool vertical = left < resizeMargin || right < resizeMargin;
        if (!horizontal && !vertical) return {};

        Qt::Edges edges;
        if (left < (horizontal ? resizeCorner : resizeMargin)) edges |= Qt::LeftEdge;
        if (right < (horizontal ? resizeCorner : resizeMargin)) edges |= Qt::RightEdge;
        if (top < (vertical ? resizeCorner : resizeMargin)) edges |= Qt::TopEdge;
        if (bottom < (vertical ? resizeCorner : resizeMargin)) edges |= Qt::BottomEdge;
        return edges;
    }

    void updateResizeCursor(Qt::Edges edges)
    {
        if (!edges) {
            unsetCursor();
            return;
        }
        const bool horizontal = edges & (Qt::LeftEdge | Qt::RightEdge);
        const bool vertical = edges & (Qt::TopEdge | Qt::BottomEdge);
        if (horizontal && vertical) {
            const bool forward = edges.testFlag(Qt::LeftEdge) == edges.testFlag(Qt::BottomEdge);
            setCursor(forward ? Qt::SizeBDiagCursor : Qt::SizeFDiagCursor);
        } else {
            setCursor(horizontal ? Qt::SizeHorCursor : Qt::SizeVerCursor);
        }
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath border;
        if (isMaximized() || isFullScreen()) {
            border.addRect(QRectF(rect()));
        } else {
            border.addRoundedRect(QRectF(rect()), 9, 9);
        }
        if (sidebarPanel && sidebarPanel->isVisible()) {
            const qreal split = qreal(sidebarPanel->geometry().right() + 1) / qMax(1, width());
            QLinearGradient colors(0, 0, width(), 0);
            colors.setColorAt(0, QColor("#e9e9e9"));
            colors.setColorAt(qMax(0.0, split - 0.0001), QColor("#e9e9e9"));
            colors.setColorAt(split, Qt::white);
            colors.setColorAt(1, Qt::white);
            painter.fillPath(border, colors);
        } else {
            painter.fillPath(border, Qt::white);
        }
    }

    bool handleWindowDrag(QEvent *event)
    {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() != Qt::LeftButton || isMaximized() || isFullScreen()) return false;
            startupGeometry = {};
            if (windowHandle() && windowHandle()->startSystemMove()) return true;
            draggingWindow = true;
            dragOffset = mouse->globalPos() - frameGeometry().topLeft();
            return true;
        }
        if (event->type() == QEvent::MouseMove && draggingWindow) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->buttons() & Qt::LeftButton) {
                move(mouse->globalPos() - dragOffset);
                return true;
            }
            draggingWindow = false;
        }
        if (event->type() == QEvent::MouseButtonRelease && draggingWindow) {
            draggingWindow = false;
            return true;
        }
        return false;
    }
    const QLocale locale = QLocale::system();
    QNetworkAccessManager network;
    QNetworkAccessManager images;
    QStackedWidget pagesStack;
    QComboBox sections, categories;
    QWidget *sidebarPanel = nullptr;
    QWidget myHeader;
    QLabel myTotal;
    QButtonGroup myKinds, myModes;
    QCheckBox selectMyPage;
    QHash<QString, QString> upgradeVersions;
    QScrollArea detailPage;
    QPushButton backButton;
    int detailGeneration = 0;
    QPushButton *maximizeButton = nullptr;
    QRect startupGeometry;
    QWidget actionPanel, paginationPanel, categoryPanel;
    QWidget categoryLead;
    QFrame categoryRule;
    QPushButton taskButton;
    QWidget *taskDrawer = nullptr;
    QWidget *taskDragBar = nullptr;
    QPoint taskPosition{-1, -1};
    QPoint taskDragOffset;
    QPushButton *installingTab = nullptr, *completedTab = nullptr;
    QWidget *emptyTasks = nullptr;
    QListWidget *taskList = nullptr;
    QString activeTask;
    QString downloadCountId;
    bool downloadCountIsDriver = false;
    QByteArray taskOutput;
    QByteArray taskLine;
    int downloadState = 0;
    int downloadPercent = 0;
    double downloadSpeed = 0;
    bool downloadCommandPending = false;
    QTimer taskAnimation;
    int taskAngle = 0;
    QStringList completedTasks;
    QPointer<QWidget> taskNotice;

    void positionTaskNotice()
    {
        if (!taskNotice) return;
        const int noticeWidth = qMin(330, width() - 24);
        const int noticeHeight = taskNotice->sizeHint().height();
        taskNotice->setGeometry(width() - noticeWidth - 12, height() - noticeHeight - 12,
                                noticeWidth, noticeHeight);
    }

    void refreshActiveRows()
    {
        if (activeTask.isEmpty()) taskAnimation.stop();
        for (int row = 0; row < apps.count(); ++row) {
            auto *item = apps.item(row);
            const bool busy = !activeTask.isEmpty() && item->data(Qt::UserRole).toString() == activeTask;
            item->setData(Qt::UserRole + 11, busy);
            if (busy) item->setData(Qt::UserRole + 12, taskAngle);
            item->setData(Qt::UserRole + 13, busy ? downloadState : 0);
            if (busy) {
                item->setData(Qt::UserRole + 14, downloadPercent);
                item->setData(Qt::UserRole + 15, downloadSpeed);
            }
        }
    }

    void readTaskProgress()
    {
        taskLine += packageJob.readAll();
        int end = 0;
        while ((end = taskLine.indexOf('\n')) >= 0) {
            const auto line = taskLine.left(end).trimmed();
            taskLine.remove(0, end + 1);
            if (line == "VOS-TASK download") {
                downloadState = 1;
                downloadCommandPending = false;
            } else if (line == "VOS-TASK paused") {
                downloadState = 2;
                downloadCommandPending = false;
                downloadSpeed = 0;
            } else if (line == "VOS-TASK apply") {
                downloadState = 0;
                downloadPercent = 100;
            } else if (line.startsWith("VOS-TASK progress ")) {
                const auto values = line.split(' ');
                if (values.size() != 4) continue;
                downloadPercent = qBound(0, values[2].toInt(), 100);
                if (downloadState == 1) downloadSpeed = values[3].toDouble();
            } else {
                taskOutput = (taskOutput + line + '\n').right(8192);
            }
        }
        refreshActiveRows();
    }

    void positionTaskDrawer()
    {
        if (!taskDrawer || !sidebarPanel) return;
        const int left = sidebarPanel->isVisible() ? sidebarPanel->width() : 0;
        const int panelWidth = qMin(380, width() - 20);
        const int panelHeight = qMin(410, height() - 24);
        const auto position = taskPosition == QPoint(-1, -1) ? QPoint(left, 12) : taskPosition;
        taskDrawer->setGeometry(qBound(10, position.x(), width() - panelWidth - 10),
                                qBound(12, position.y(), height() - panelHeight - 12),
                                panelWidth, panelHeight);
    }

    void createTaskDrawer()
    {
        taskDrawer = new QWidget(this);
        taskDrawer->setObjectName("storeTaskDrawer");
        taskDrawer->setAttribute(Qt::WA_StyledBackground);
        taskDrawer->setStyleSheet(
            "QWidget#storeTaskDrawer { background: #edf2f8; border: 1px solid #b9c7d7; border-radius: 9px; }"
            "QPushButton[taskTab=true] { background: #fff; border: 1px solid #c6d1df; border-radius: 7px; }"
            "QPushButton[taskTab=true]:checked { background: #007aff; color: white; }");
        auto *layout = new QVBoxLayout(taskDrawer);
        layout->setContentsMargins(16, 10, 16, 12);
        taskDragBar = new QWidget;
        taskDragBar->setFixedHeight(32);
        taskDragBar->setCursor(Qt::SizeAllCursor);
        taskDragBar->installEventFilter(this);
        auto *top = new QHBoxLayout(taskDragBar);
        top->setContentsMargins(0, 0, 0, 0);
        top->addStretch();
        auto *close = new QPushButton;
        close->setCursor(Qt::PointingHandCursor);
        close->setObjectName("task_manager_close_pushButton");
        close->setAccessibleName(label("Close", "Đóng", "关闭"));
        close->setFixedSize(30, 30);
        connect(close, &QPushButton::clicked, taskDrawer, &QWidget::hide);
        top->addWidget(close);
        layout->addWidget(taskDragBar);
        auto *tabs = new QHBoxLayout;
        tabs->setSpacing(10);
        auto *group = new QButtonGroup(taskDrawer);
        installingTab = new QPushButton;
        completedTab = new QPushButton;
        for (auto *tab : {installingTab, completedTab}) {
            tab->setCursor(Qt::PointingHandCursor);
            tab->setCheckable(true);
            tab->setProperty("taskTab", true);
            tab->setFixedHeight(30);
            group->addButton(tab);
            tabs->addWidget(tab, 1);
            connect(tab, &QPushButton::clicked, this, [this] { refreshTasks(); });
        }
        installingTab->setChecked(true);
        layout->addLayout(tabs);
        taskList = new QListWidget;
        layout->addWidget(taskList, 1);
        emptyTasks = new QWidget;
        auto *empty = new QVBoxLayout(emptyTasks);
        empty->addSpacing(64);
        auto *icon = new QLabel;
        icon->setPixmap(QPixmap(":/image/no_download_task_icon.png"));
        icon->setAlignment(Qt::AlignCenter);
        empty->addWidget(icon);
        auto *message = new QLabel(label("No Tasks", "Không có tác vụ", "暂无任务"));
        message->setAlignment(Qt::AlignCenter);
        message->setStyleSheet("font-size: 18px; color: #888;");
        empty->addWidget(message);
        empty->addStretch();
        layout->addWidget(emptyTasks, 1);
    }

    void refreshTasks()
    {
        if (!taskDrawer) return;
        installingTab->setText(label("Installing(%1)", "Đang xử lý (%1)", "正在处理(%1)").arg(activeTask.isEmpty() ? 0 : 1));
        completedTab->setText(label("Completed(%1)", "Hoàn tất (%1)", "已完成(%1)").arg(completedTasks.size()));
        taskList->clear();
        if (completedTab->isChecked()) taskList->addItems(completedTasks);
        else if (!activeTask.isEmpty()) taskList->addItem(activeTask);
        emptyTasks->setVisible(taskList->count() == 0);
        taskList->setVisible(taskList->count() != 0);
    }
    QButtonGroup categoryChips;
    QWidget driverPanel;
    QButtonGroup driverChips;
    QGridLayout *driverGrid = nullptr;
    QLabel driverTotal;
    QString driverCategory, driverCategoryTitle;
    int driverColumns = 0;
    QGridLayout *categoryGrid = nullptr;
    int categoryColumns = 0;
    int categoryChipWidth = 0;
    int mustHavesSection = -1;
    int officeSection = -1;
    int toolsSection = -1;
    QListWidget navigationList;
    QLineEdit search;
    QListWidget apps;
    QLabel heading, status, pageLabel;
    QPointer<QLabel> hotBanner;
    QPixmap bannerImage;
    QPushButton backToHot;
    enum class HotPage { Overview, Popular, Recent };
    HotPage hotPage = HotPage::Overview;
    bool bannerRequested = false;
    QPushButton previous, next;
    int totalPages = 1;
    QPointer<QLabel> groupBanner;
    QHash<QString, QPixmap> groupImages;
    QSet<QString> checkedGroupApps;
    QWidget *groupPages = nullptr;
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
        button->setCursor(Qt::PointingHandCursor);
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
        const bool drivers = sections.currentIndex() == 2;
        driverPanel.setVisible(drivers && !driverChips.buttons().isEmpty());
        driverTotal.setVisible(drivers);
        if (drivers || driverColumns == 0) {
            const int space = width() - (wide ? sidebarPanel->width() : 0) - 36;
            const int columns = qMax(1, (space + 8) / 108);
            if (columns != driverColumns || driverGrid->count() != driverChips.buttons().size()) {
                driverColumns = columns;
                for (int i = 0; i < driverChips.buttons().size(); ++i) {
                    auto *button = driverChips.button(i);
                    driverGrid->removeWidget(button);
                    driverGrid->addWidget(button, i / columns, i % columns, Qt::AlignLeft);
                }
            }
        }
        categories.setVisible(all && !wide);
        categoryPanel.setVisible(all && wide);
        categoryLead.setVisible(all && wide);
        categoryRule.setVisible((all && wide) || drivers);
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

    void setStatus(const QString &text)
    {
        status.setText(text);
        status.setVisible(!text.isEmpty());
    }

    void updatePagination()
    {
        const bool paged = sections.currentIndex() != 1 || hotPage != HotPage::Overview;
        paginationPanel.setVisible(paged);
        const bool numbered = featuredGroup() || sections.currentIndex() == 2 || sections.currentIndex() == 3;
        previous.setVisible(!numbered);
        next.setVisible(!numbered);
        pageLabel.setVisible(!numbered);
        if (groupPages) groupPages->setVisible(numbered);
    }

    bool featuredGroup() const
    {
        return sections.currentIndex() >= 4 &&
               (sections.currentData().toString() == "1" || sections.currentData().toString() == "2");
    }

    void addGroupHeader()
    {
        auto *row = new QListWidgetItem(&apps);
        row->setFlags(Qt::ItemIsEnabled);
        groupBanner = new QLabel;
        groupBanner->setObjectName("bigImage_label");
        groupBanner->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        apps.setItemWidget(row, groupBanner);
        const auto id = sections.currentData().toString();
        const QUrl url(sections.currentData(Qt::UserRole + 1).toString());
        if (!groupImages.contains(id) && url.scheme() == "https" && url.host() == "linux.hocdev.com") {
            QNetworkRequest request(url);
            request.setTransferTimeout(15000);
            request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
            auto *reply = images.get(request);
            connect(reply, &QNetworkReply::readyRead, this, [reply] {
                if (reply->bytesAvailable() > 4 * 1024 * 1024) reply->abort();
            });
            connect(reply, &QNetworkReply::finished, this, [this, reply, id] {
                reply->deleteLater();
                QPixmap image;
                if (reply->error() == QNetworkReply::NoError && image.loadFromData(reply->readAll())) {
                    groupImages.insert(id, image);
                    fitBanner();
                }
            });
        }
        fitBanner();

        auto *titleRow = new QListWidgetItem(&apps);
        titleRow->setFlags(Qt::ItemIsEnabled);
        titleRow->setSizeHint(QSize(0, 36));
        auto *title = new QLabel(sections.currentText());
        title->setObjectName("sectionHeading");
        title->setIndent(0);
        apps.setItemWidget(titleRow, title);
    }

    void updateGroupPages()
    {
        auto *layout = static_cast<QHBoxLayout *>(groupPages->layout());
        while (auto *item = layout->takeAt(0)) {
            item->widget()->deleteLater();
            item->widget()->hide();
            delete item;
        }
        auto add = [this, layout](const QString &text, int target, bool enabled, bool current = false) {
            auto *button = new QPushButton(text);
            button->setCursor(Qt::PointingHandCursor);
            button->setMinimumSize(22, 22);
            button->setEnabled(enabled);
            button->setStyleSheet(current ? "background: #edf6ff; border: 1px solid #007aff; border-radius: 4px;"
                                          : "background: #f5f5f5; border-radius: 4px; padding: 0 4px;");
            connect(button, &QPushButton::clicked, this, [this, target] { loadApps(target); });
            layout->addWidget(button);
        };
        add(label("First", "Đầu", "首页"), 1, page > 1);
        add(QStringLiteral("‹"), page - 1, page > 1);
        const int start = qBound(1, page - 2, qMax(1, totalPages - 4));
        for (int i = start; i <= qMin(totalPages, start + 4); ++i)
            add(QString::number(i), i, i != page, i == page);
        add(QStringLiteral("›"), page + 1, page < totalPages);
        add(label("End", "Cuối", "末页"), totalPages, page < totalPages);
    }

    void fitBanner()
    {
        if (groupBanner && featuredGroup() && apps.count() && apps.itemWidget(apps.item(0)) == groupBanner) {
            const auto source = groupImages.value(sections.currentData().toString());
            apps.item(0)->setHidden(source.isNull());
            if (source.isNull()) return;
            const auto scaled = source.scaled(QSize(qBound(1, apps.viewport()->width() - 16, 780), 250),
                                              Qt::KeepAspectRatio, Qt::SmoothTransformation);
            groupBanner->setPixmap(scaled);
            apps.item(0)->setSizeHint(QSize(0, scaled.height() + 12));
        }
        if (!hotBanner || sections.currentIndex() != 1 || hotPage != HotPage::Overview) return;
        auto *row = apps.item(0);
        if (!row) return;
        row->setHidden(bannerImage.isNull());
        if (bannerImage.isNull()) return;
        const int available = qMax(1, apps.viewport()->width() - 16);
        const auto image = bannerImage.scaled(QSize(qMin(available, 780), 250),
                                              Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QPixmap rounded(image.size());
        rounded.fill(Qt::transparent);
        QPainter painter(&rounded);
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath outline;
        outline.addRoundedRect(QRectF(rounded.rect()), 10, 10);
        painter.setClipPath(outline);
        painter.drawPixmap(0, 0, image);
        painter.end();
        hotBanner->setPixmap(rounded);
        row->setSizeHint(QSize(0, image.height() + 16));
        for (auto *header : apps.findChildren<QWidget *>("hotSectionHeader")) {
            auto *layout = header->layout();
            auto margins = layout->contentsMargins();
            margins.setRight(qMax(0, apps.viewport()->width() - image.width()));
            layout->setContentsMargins(margins);
        }
    }

    void showHotPage(HotPage page)
    {
        hotPage = page;
        heading.setText(page == HotPage::Recent ? label("New Arrivals", "Ứng dụng mới", "最新上架")
                                                : label("Popular Apps", "Ứng dụng phổ biến", "热门应用"));
        heading.setVisible(page != HotPage::Overview);
        backToHot.setVisible(page != HotPage::Overview);
        loadApps(1);
    }

    void addHotHeading(const char *name, const QString &title, HotPage page)
    {
        auto *row = new QListWidgetItem(&apps);
        row->setFlags(Qt::ItemIsEnabled);
        row->setSizeHint(QSize(0, 38));
        auto *header = new QWidget;
        header->setObjectName("hotSectionHeader");
        header->setStyleSheet(QStringLiteral("background: white;"));
        auto *layout = new QHBoxLayout(header);
        layout->setContentsMargins(0, 3, 8, 0);
        auto *text = new QLabel(title);
        text->setObjectName(QString::fromLatin1(name));
        auto *all = new QPushButton(label("View All", "Xem tất cả", "查看全部"));
        all->setObjectName("showAll_lebel");
        all->setCursor(Qt::PointingHandCursor);
        connect(all, &QPushButton::clicked, this, [this, page] { showHotPage(page); });
        layout->addWidget(text, 1);
        layout->addWidget(all);
        apps.setItemWidget(row, header);
    }

    void loadBanner()
    {
        bannerRequested = true;
        request("software/advertise/queryAllList", {}, [this](const QJsonValue &result) {
            const auto banners = result.toArray();
            if (banners.isEmpty()) {
                bannerRequested = false;
                return;
            }
            const QUrl url(banners.first().toObject().value("img").toString());
            if (url.scheme() != "https" || url.host() != "linux.hocdev.com") return;
            QNetworkRequest req(url);
            req.setTransferTimeout(15000);
            req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
            auto *reply = images.get(req);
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

    void appendApps(const QJsonArray &entries, int serial, bool drivers, int rowHeight, int limit = -1)
    {
        const int count = limit < 0 ? entries.size() : qMin(limit, entries.size());
        for (int i = 0; i < count; ++i) {
            const auto app = entries.at(i).toObject();
            auto title = app.value(drivers ? "driveName" : "title").toString();
            auto summary = app.value(drivers ? "descript" : "short_desc").toString().simplified();
            static const QRegularExpression han(QStringLiteral("\\p{Han}"));
            if (drivers && locale.language() != QLocale::Chinese && han.match(title).hasMatch()) {
                const auto model = app.value("model").toString().simplified();
                const auto package = app.value("packageName").toString();
                static const QHash<QString, QString> brands{
                    {"理光", "Ricoh"}, {"夏普", "Sharp"}, {"惠普", "HP"},
                    {"三星", "Samsung"}, {"佳能", "Canon"}, {"爱普生", "Epson"},
                    {"兄弟", "Brother"}, {"联想", "Lenovo"}, {"赛文", "Savin"}
                };
                QString brand;
                for (auto it = brands.cbegin(); it != brands.cend(); ++it) {
                    if (title.startsWith(it.key())) { brand = it.value(); break; }
                }
                auto displayModel = title;
                displayModel.remove(han);
                displayModel = displayModel.simplified();
                if (!displayModel.isEmpty() && displayModel.front().isLetterOrNumber()) {
                    if (!brand.isEmpty() && !displayModel.startsWith(brand, Qt::CaseInsensitive))
                        displayModel.prepend(brand + ' ');
                    title = displayModel;
                } else {
                    title = !model.isEmpty() && !han.match(model).hasMatch() ? model : package;
                }
                if (title.isEmpty()) title = label("Driver", "Trình điều khiển", "驱动程序");
                if (summary == title) summary.clear();
            }
            if (drivers && locale.language() != QLocale::Chinese && han.match(summary).hasMatch())
                summary = app.value("packageName").toString();
            if (summary == title) summary.clear();
            auto *item = new QListWidgetItem(summary.isEmpty() ? title : title + "\n" + summary, &apps);
            if (sections.currentIndex() == 1 && hotPage == HotPage::Overview)
                item->setData(Qt::UserRole + 10, i == count - 1 ? 2 : 1);
            else if (sections.currentIndex() == 0)
                item->setData(Qt::UserRole + 10, 3);
            item->setData(Qt::UserRole, app.value("packageName").toString());
            item->setData(drivers ? Qt::UserRole + 16 : Qt::UserRole + 1,
                          app.value("id").toString());
            if ((featuredGroup() || sections.currentIndex() == toolsSection) &&
                !app.value("id").toString().isEmpty()) {
                const auto key = sections.currentData().toString() + '/' + app.value("id").toString();
                const auto checked = checkedGroupApps.contains(key);
                item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
                item->setData(Qt::UserRole + 9, key);
            }
            if (drivers) item->setData(Qt::UserRole + 8, true);
            if (app.value("score").isDouble() || app.value("score").isString())
                item->setData(Qt::UserRole + 2, app.value("score").toVariant().toDouble());
            item->setSizeHint(QSize(0, rowHeight));
            loadIcon(item, app, serial);
        }
    }

    void loadHotOverview(int serial)
    {
        QUrlQuery group;
        group.addQueryItem("groupId", popularGroupId());
        request("software/group/queryTop6SoftwareListByGroupId", group, [this, serial](const QJsonValue &popular) {
            if (serial != generation) return;
            hotBanner = nullptr;
            groupBanner = nullptr;
            apps.clear();
            auto *bannerRow = new QListWidgetItem(&apps);
            bannerRow->setFlags(Qt::ItemIsEnabled);
            hotBanner = new QLabel;
            hotBanner->setObjectName("switcher_widget");
            hotBanner->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            hotBanner->setStyleSheet(QStringLiteral("background: white;"));
            apps.setItemWidget(bannerRow, hotBanner);
            fitBanner();
            addHotHeading("hotText_label", label("Popular Apps", "Ứng dụng phổ biến", "热门应用"), HotPage::Popular);
            const auto popularApps = popular.toArray();
            appendApps(popularApps, serial, false, 65, 3);
            apps.scrollToTop();

            QUrlQuery recentQuery;
            recentQuery.addQueryItem("sort", "1");
            recentQuery.addQueryItem("pageSize", "3");
            request("software/queryPageListByCategoryId", recentQuery,
                    [this, serial, popularApps](const QJsonValue &recent) {
                if (serial != generation) return;
                auto *separator = new QListWidgetItem(&apps);
                separator->setFlags(Qt::NoItemFlags);
                separator->setSizeHint(QSize(0, 20));
                auto *divider = new QWidget;
                auto *dividerLayout = new QVBoxLayout(divider);
                dividerLayout->setContentsMargins(0, 6, 8, 0);
                auto *line = new QFrame;
                line->setFixedHeight(1);
                line->setStyleSheet(QStringLiteral("background: #e9e9e9;"));
                dividerLayout->addWidget(line);
                dividerLayout->addStretch();
                apps.setItemWidget(separator, divider);
                addHotHeading("newUpText_label", label("New Arrivals", "Ứng dụng mới", "最新上架"), HotPage::Recent);
                const auto recentApps = recent.toObject().value("records").toArray();
                appendApps(recentApps, serial, false, 65);
                setStatus(popularApps.isEmpty() && recentApps.isEmpty() ?
                               label("Could not load applications", "Không tải được danh sách ứng dụng",
                                     "无法加载应用") : QString());
                loadRowActions(serial);
                fitBanner();
                if (checkCatalogue) {
                    qInfo("Hot Apps: %d popular, %d new",
                          qMin(3, popularApps.size()), recentApps.size());
                    QCoreApplication::exit(popularApps.isEmpty() || recentApps.isEmpty() ? 1 : 0);
                }
            });
        });
    }

    static QString popularGroupId()
    {
        return QStringLiteral("1468875986123636738");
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
        auto *reply = images.get(request);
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
        actionPanel.setVisible(sections.currentIndex() == 3 &&
                               ((item && item->checkState() == Qt::Checked) ||
                                packageJob.state() != QProcess::NotRunning));
        const bool ready = packageJob.state() == QProcess::NotRunning && packageStateKnown;
        install.setEnabled(ready && !installed);
        update.setEnabled(ready && installed);
        remove.setEnabled(ready && installed);
        open.setEnabled(ready && installed);
        details.setEnabled(item && (!item->data(Qt::UserRole + 1).toString().isEmpty() ||
                                    !item->data(Qt::UserRole + 5).toString().isEmpty()));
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
        const auto version = item->data(Qt::UserRole + 5).toString();
        if (id.isEmpty() && version.isEmpty()) return;
        const auto package = item->data(Qt::UserRole).toString();
        const auto localVersion = item->data(Qt::UserRole + 7).toString();
        QJsonObject local;
        if (!version.isEmpty()) {
            local.insert("title", item->text().section('\n', 0, 0));
            local.insert("description", item->text().section('\n', 1));
            local.insert("cversion", localVersion.isEmpty() ? version : localVersion);
            local.insert("localSize", item->data(Qt::UserRole + 6).toString());
        }
        openDetails(id, package, item->icon(), local);
    }

    void openDetails(const QString &id, const QString &package, const QIcon &icon,
                     const QJsonObject &local = {})
    {
        const int serial = ++detailGeneration;
        auto *loading = new QLabel(label("Loading details…", "Đang tải chi tiết…", "正在加载详情…"));
        loading->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        detailPage.setWidget(loading);
        pagesStack.setCurrentWidget(&detailPage);
        backButton.show();
        const auto render = [this, serial, icon, local, package](const QJsonValue &result) {
            if (serial != detailGeneration) return;
            auto app = result.toObject();
            if (app.isEmpty()) app = local;
            if (!local.isEmpty()) app.insert("cversion", local.value("cversion"));
            auto *body = new QWidget;
            body->setAttribute(Qt::WA_StyledBackground);
            body->setObjectName("storeDetail");
            body->setStyleSheet("QWidget#storeDetail { background: white; }");
            auto *layout = new QVBoxLayout(body);
            layout->setContentsMargins(0, 2, 0, 12);
            layout->setSpacing(8);
            auto plain = [](const QString &text) {
                auto *widget = new QLabel(text);
                widget->setTextFormat(Qt::PlainText);
                widget->setWordWrap(true);
                return widget;
            };
            if (app.isEmpty()) {
                layout->addWidget(plain(label("Could not load details", "Không tải được chi tiết", "无法加载详情")));
                layout->addStretch();
                detailPage.setWidget(body);
                return;
            }
            auto *identity = new QHBoxLayout;
            auto *picture = new QLabel;
            const auto setPicture = [](QLabel *target, const QPixmap &pixmap) {
                if (pixmap.isNull()) return;
                target->setPixmap(pixmap.scaled(80, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            };
            setPicture(picture, icon.pixmap(80, 80));
            picture->setFixedSize(80, 80);
            picture->setAlignment(Qt::AlignCenter);
            const QUrl iconUrl(app.value("iconPath").toString());
            if (iconUrl.scheme() == "https" && iconUrl.host() == "linux.hocdev.com") {
                QNetworkRequest request(iconUrl);
                request.setTransferTimeout(10000);
                request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
                auto *reply = images.get(request);
                connect(reply, &QNetworkReply::readyRead, reply, [reply] {
                    if (reply->bytesAvailable() > 512 * 1024) reply->abort();
                });
                connect(reply, &QNetworkReply::finished, this,
                        [reply, target = QPointer<QLabel>(picture), setPicture] {
                    reply->deleteLater();
                    QPixmap pixmap;
                    if (target && reply->error() == QNetworkReply::NoError && pixmap.loadFromData(reply->readAll()))
                        setPicture(target, pixmap);
                });
            }
            identity->addWidget(picture);
            identity->addSpacing(22);
            auto *name = new QVBoxLayout;
            auto *title = plain(app.value("title").toString());
            title->setStyleSheet("font-size: 22px; font-weight: bold;");
            name->addWidget(title);
            auto *version = plain(app.value("cversion").toString());
            version->setStyleSheet("color: #888;");
            name->addWidget(version);
            identity->addLayout(name, 1);
            if (validPackage(package)) {
                auto *uninstall = new QPushButton(label("Remove", "Gỡ", "卸载"), body);
                uninstall->setStyleSheet("QPushButton { color: #ba2534; background: #fff0f1;"
                                         " border: 0; border-radius: 8px; padding: 6px 14px; }"
                                         "QPushButton:hover { background: #ffe2e5; }");
                uninstall->setCursor(Qt::PointingHandCursor);
                uninstall->hide();
                identity->addWidget(uninstall);
                const auto appTitle = app.value("title").toString();
                connect(uninstall, &QPushButton::clicked, this, [this, package, appTitle] {
                    changePackage("remove", package, appTitle);
                });
                const auto checkRemovable = [this, button = QPointer<QPushButton>(uninstall), package] {
                    auto *query = new QProcess(this);
                    connect(query, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                            query, [button, query](int code, QProcess::ExitStatus status) {
                        if (button)
                            button->setVisible(status == QProcess::NormalExit && code == 0 &&
                                               query->readAllStandardOutput().trimmed() == "installed");
                        query->deleteLater();
                    });
                    connect(query, &QProcess::errorOccurred, query, [query](QProcess::ProcessError error) {
                        if (error == QProcess::FailedToStart) query->deleteLater();
                    });
                    query->start("/usr/bin/dpkg-query", {"-W", "-f=${db:Status-Status}", "--", package});
                };
                connect(&packageJob, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                        uninstall, checkRemovable);
                checkRemovable();
            }
            layout->addLayout(identity);

            const auto separator = [layout] {
                auto *line = new QFrame;
                line->setFixedHeight(1);
                line->setStyleSheet("background: #e5e5e5;");
                layout->addWidget(line);
            };
            layout->addSpacing(10);
            separator();
            auto *metrics = new QGridLayout;
            metrics->setVerticalSpacing(6);
            auto addMetric = [&](int column, const QString &caption, const QString &value) {
                auto *key = plain(caption);
                key->setAlignment(Qt::AlignCenter);
                key->setStyleSheet("color: #888;");
                auto *data = plain(value);
                data->setAlignment(Qt::AlignCenter);
                data->setStyleSheet("font-weight: bold;");
                metrics->addWidget(key, 0, column);
                metrics->addWidget(data, 1, column);
                metrics->setColumnStretch(column, 1);
            };
            auto category = app.value(locale.language() == QLocale::Chinese ? "categoryName" : "categoryNameEN").toString();
            addMetric(0, label("Category", "Danh mục", "分类"), category);
            addMetric(1, label("Downloads", "Lượt tải", "下载"), app.value("totalDownloadedCount").toVariant().toString());
            addMetric(2, label("Rating", "Đánh giá", "评分"), {});
            auto *stars = qobject_cast<QLabel *>(metrics->itemAtPosition(1, 2)->widget());
            QPixmap starStrip(74, 14);
            starStrip.fill(Qt::transparent);
            QPainter starPainter(&starStrip);
            const auto score = qBound(0.0, app.value("score").toVariant().toDouble(), 5.0);
            for (int i = 0; i < 5; ++i) {
                const auto name = score >= i + 0.75 ? ":/image/shixing_start.png"
                    : score >= i + 0.25 ? ":/image/ban_shixin_xing.png" : ":/image/kongxin_star.png";
                QIcon(QString::fromLatin1(name)).paint(&starPainter, QRect(i * 15, 1, 12, 12));
            }
            starPainter.end();
            stars->setPixmap(starStrip);
            stars->setAccessibleName(QString::number(score));
            addMetric(3, label("Size", "Kích thước", "大小"), app.contains("size")
                ? locale.formattedDataSize(app.value("size").toVariant().toLongLong())
                : app.value("localSize").toString());
            layout->addLayout(metrics);
            separator();
            layout->addSpacing(4);
            auto *preview = plain(label("Preview", "Xem trước", "预览"));
            preview->setObjectName("sectionHeading");
            layout->addWidget(preview);
            const auto screenshots = app.value("imgList").toArray();
            for (const auto &entry : screenshots) {
                const QUrl url(entry.toString());
                if (url.scheme() != "https" || url.host() != "linux.hocdev.com") continue;
                auto *image = new QLabel;
                image->hide();
                layout->addWidget(image);
                QNetworkRequest request(url);
                request.setTransferTimeout(10000);
                request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
                auto *reply = images.get(request);
                connect(reply, &QNetworkReply::readyRead, reply, [reply] {
                    if (reply->bytesAvailable() > 4 * 1024 * 1024) reply->abort();
                });
                connect(reply, &QNetworkReply::finished, this, [reply, target = QPointer<QLabel>(image), this] {
                    reply->deleteLater();
                    QPixmap screenshot;
                    if (target && reply->error() == QNetworkReply::NoError && screenshot.loadFromData(reply->readAll())) {
                        target->setPixmap(screenshot.scaledToWidth(qMin(screenshot.width(), detailPage.viewport()->width() - 20),
                                                                 Qt::SmoothTransformation));
                        target->show();
                    }
                });
            }
            if (screenshots.isEmpty()) {
                auto *emptyPreview = new QWidget;
                emptyPreview->setMinimumHeight(235);
                layout->addWidget(emptyPreview);
            }
            layout->addWidget(plain(app.value("description").toString()));
            bool hasRelatedApps = false;
            for (const auto &entry : app.value("relatedList").toArray()) {
                const auto related = entry.toObject();
                const auto relatedId = related.value("id").toString();
                const auto relatedPackage = related.value("packageName").toString();
                auto title = related.value("title").toString().simplified();
                if (relatedId.isEmpty() || !validPackage(relatedPackage)) continue;
                if (title.isEmpty()) title = relatedPackage;
                if (!hasRelatedApps) {
                    separator();
                    auto *relatedTitle = plain(label("Related apps", "Ứng dụng liên quan", "相关应用"));
                    relatedTitle->setObjectName("sectionHeading");
                    layout->addWidget(relatedTitle);
                    hasRelatedApps = true;
                }
                auto *link = new QPushButton(title.replace('&', QStringLiteral("&&")));
                link->setCursor(Qt::PointingHandCursor);
                link->setStyleSheet("QPushButton { text-align: left; padding: 8px 12px; color: #007aff;"
                                    " background: #f6f7f9; border: 1px solid transparent; border-radius: 7px; }"
                                    " QPushButton:hover { background: #edf4ff; }"
                                    " QPushButton:focus { border-color: #007aff; }");
                connect(link, &QPushButton::clicked, this, [this, relatedId, relatedPackage] {
                    openDetails(relatedId, relatedPackage, {});
                });
                layout->addWidget(link);
            }
            layout->addStretch();
            detailPage.setWidget(body);
            detailPage.verticalScrollBar()->setValue(0);
        };
        const auto fetch = [this, render](const QString &softwareId) {
            QUrlQuery query;
            query.addQueryItem("softwareId", softwareId);
            request("software/getSoftwareById", query, render);
        };
        if (!id.isEmpty()) {
            fetch(id);
        } else {
            QUrlQuery query;
            query.addQueryItem("keyword", package);
            query.addQueryItem("pageSize", "100");
            request("software/queryPageListByCategoryId", query,
                    [this, serial, package, fetch, render](const QJsonValue &result) {
                if (serial != detailGeneration) return;
                for (const auto &entry : result.toObject().value("records").toArray()) {
                    const auto match = entry.toObject();
                    if (match.value("packageName").toString() == package && !match.value("id").toString().isEmpty()) {
                        fetch(match.value("id").toString());
                        return;
                    }
                }
                render({});
            });
        }
    }

    void closeDetails()
    {
        ++detailGeneration;
        pagesStack.setCurrentIndex(0);
        backButton.hide();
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
            setStatus(label("No desktop launcher found", "Không tìm thấy lối mở ứng dụng",
                                 "找不到桌面启动器"));
        });
        connect(listing, &QProcess::errorOccurred, listing, [listing](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) listing->deleteLater();
        });
        listing->start("/usr/bin/dpkg-query", {"-L", name});
    }

    void reportPackageError(const QString &package)
    {
        if (taskNotice) {
            taskNotice->hide();
            taskNotice->deleteLater();
        }
        auto *notice = new QWidget(this);
        taskNotice = notice;
        notice->setObjectName("taskFailureNotice");
        notice->setAttribute(Qt::WA_StyledBackground);
        notice->setStyleSheet("QWidget#taskFailureNotice { background: white; border: 1px solid #c9c9c9; border-radius: 5px; }");
        auto *row = new QHBoxLayout(notice);
        row->setContentsMargins(12, 8, 8, 8);
        auto *warning = new QLabel(QStringLiteral("ⓘ"));
        warning->setStyleSheet("color: #e53935; font-size: 23px;");
        row->addWidget(warning);
        auto *text = new QVBoxLayout;
        auto *title = new QLabel(label("Package operation failed", "Thao tác gói thất bại", "软件包操作失败"));
        title->setStyleSheet("font-weight: bold;");
        text->addWidget(title);
        auto *summary = new QLabel(package);
        summary->setTextFormat(Qt::PlainText);
        summary->setWordWrap(true);
        text->addWidget(summary);
        row->addLayout(text, 1);
        auto *close = new QPushButton(QStringLiteral("×"));
        close->setCursor(Qt::PointingHandCursor);
        close->setAccessibleName(label("Close", "Đóng", "关闭"));
        connect(close, &QPushButton::clicked, notice, &QWidget::deleteLater);
        row->addWidget(close, 0, Qt::AlignTop);
        const auto details = QString::fromLocal8Bit(taskOutput + taskLine).trimmed();
        notice->setToolTip((details.isEmpty() ? packageJob.errorString() : details).toHtmlEscaped());
        positionTaskNotice();
        notice->show();
        notice->raise();
        QTimer::singleShot(10000, notice, &QWidget::deleteLater);
    }

    void changePackage(const QString &action, const QString &package = {}, const QString &appTitle = {})
    {
        const auto name = package.isEmpty() ? selectedPackage() : package;
        if (!validPackage(name) || packageJob.state() != QProcess::NotRunning) return;
        if (action == "remove") {
            QDialog confirmation(this);
            confirmation.setWindowTitle(label("Remove application", "Gỡ ứng dụng", "卸载应用"));
            confirmation.setMinimumWidth(340);
            confirmation.setStyleSheet("QDialog { background: white; }");
            auto *layout = new QVBoxLayout(&confirmation);
            layout->setContentsMargins(20, 18, 20, 16);
            layout->setSpacing(12);
            const auto title = package.isEmpty() ? apps.currentItem()->text().section('\n', 0, 0).trimmed() : appTitle;
            auto *heading = new QLabel(title.isEmpty() ? name : title);
            heading->setTextFormat(Qt::PlainText);
            heading->setWordWrap(true);
            heading->setStyleSheet("font-size: 17px; font-weight: bold; color: #24292f;");
            layout->addWidget(heading);
            auto *message = new QLabel(label("Remove this application from your computer?",
                                             "Gỡ ứng dụng này khỏi máy tính?",
                                             "要从计算机卸载此应用吗？"));
            message->setWordWrap(true);
            layout->addWidget(message);
            layout->addSpacing(6);
            auto *actions = new QHBoxLayout;
            actions->setSpacing(10);
            actions->addStretch();
            auto *cancel = new QPushButton(label("Cancel", "Hủy", "取消"));
            auto *confirm = new QPushButton(label("Remove", "Gỡ", "卸载"));
            cancel->setStyleSheet("QPushButton { background: #f0f1f3; color: #24292f; border: 1px solid transparent;"
                                  " border-radius: 8px; padding: 6px 16px; } QPushButton:hover { background: #e4e7eb; }"
                                  " QPushButton:focus { border-color: #007aff; }");
            confirm->setStyleSheet("QPushButton { background: #c83241; color: white; border: 1px solid transparent;"
                                   " border-radius: 8px; padding: 6px 16px; } QPushButton:hover { background: #a72533; }"
                                   " QPushButton:focus { border-color: #641820; }");
            cancel->setCursor(Qt::PointingHandCursor);
            confirm->setCursor(Qt::PointingHandCursor);
            cancel->setDefault(true);
            confirm->setAutoDefault(false);
            actions->addWidget(cancel);
            actions->addWidget(confirm);
            layout->addLayout(actions);
            connect(cancel, &QPushButton::clicked, &confirmation, &QDialog::reject);
            connect(confirm, &QPushButton::clicked, &confirmation, &QDialog::accept);
            if (confirmation.exec() != QDialog::Accepted) return;
        }

        packageJob.setProcessChannelMode(QProcess::MergedChannels);
        const auto verb = action == "remove" ? action : "prepare-" + action;
        auto arguments = packageArguments(verb, name);
        arguments.prepend("--disable-internal-agent");
        activeTask = name;
        downloadCountId.clear();
        if (action == "install") {
            const auto *item = apps.currentItem();
            if (item) {
                downloadCountIsDriver = item->data(Qt::UserRole + 8).toBool();
                downloadCountId = item->data(downloadCountIsDriver ? Qt::UserRole + 16 : Qt::UserRole + 1).toString();
            }
        }
        downloadPercent = 0;
        downloadSpeed = 0;
        downloadState = 0;
        downloadCommandPending = false;
        taskLine.clear();
        taskOutput.clear();
        if (!taskAnimation.isActive()) taskAnimation.start(90);
        refreshActiveRows();
        refreshTasks();
        packageJob.start("/usr/bin/pkexec", arguments);
        updateActions();
        setStatus({});
    }

    QString label(const char *en, const char *vi, const char *zh) const
    {
        if (locale.language() == QLocale::Vietnamese) return QString::fromUtf8(vi);
        if (locale.language() == QLocale::Chinese) return QString::fromUtf8(zh);
        return QString::fromUtf8(en);
    }

    void request(const QString &endpoint, QUrlQuery query,
                 std::function<void(const QJsonValue &)> done, bool retry = true)
    {
        QUrl url(QStringLiteral("https://linux.hocdev.com/COS_SoftWareCenter/") +
                 endpoint + QStringLiteral("/index.php"));
        auto parameters = query;
        parameters.addQueryItem("language", locale.bcp47Name());
        url.setQuery(parameters);
        QNetworkRequest req(url);
        req.setTransferTimeout(10000);
        req.setPriority(QNetworkRequest::HighPriority);
        auto *reply = network.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, endpoint, query, done, retry] {
            const auto error = reply->error();
            const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (retry && error != QNetworkReply::NoError && (statusCode == 0 || statusCode == 429 || statusCode >= 500)) {
                bool hasRetryAfter = false;
                const int seconds = reply->rawHeader("Retry-After").toInt(&hasRetryAfter);
                const int delay = hasRetryAfter ? qBound(1, seconds, 30) * 1000
                                                : statusCode == 429 ? 4000 : 250;
                reply->deleteLater();
                QTimer::singleShot(delay, this, [this, endpoint, query, done] { request(endpoint, query, done, false); });
                return;
            }
            const auto response = QJsonDocument::fromJson(reply->readAll()).object();
            const bool success = error == QNetworkReply::NoError && response.value("success").toBool();
            if (!success) qWarning("Store API %s: HTTP %d, %s", qPrintable(endpoint), statusCode,
                                   qPrintable(reply->errorString()));
            reply->deleteLater();
            done(success ? response.value("result") : QJsonValue());
        });
    }

    void loadApps(int wantedPage, bool updatesLoaded = false)
    {
        const int serial = ++generation;
        previous.setEnabled(false);
        next.setEnabled(false);
        groupPages->setEnabled(false);
        setStatus(label("Loading applications…", "Đang tải ứng dụng…", "正在加载应用…"));
        if (sections.currentIndex() == 1 && hotPage == HotPage::Overview) {
            loadHotOverview(serial);
            return;
        }
        if (sections.currentIndex() == 3) {
            pageLabel.clear();
            const bool drivers = myKinds.checkedId() == 1;
            const bool updates = myModes.checkedId() == 1;
            if (updates && !updatesLoaded) {
                auto *query = new QProcess(this);
                connect(query, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                        [this, query, serial, wantedPage](int code, QProcess::ExitStatus exitStatus) {
                    const auto lines = QString::fromUtf8(query->readAllStandardOutput()).split('\n');
                    query->deleteLater();
                    if (serial != generation) return;
                    upgradeVersions.clear();
                    if (code != 0 || exitStatus != QProcess::NormalExit) {
                        setStatus(label("Could not read updates", "Không đọc được bản cập nhật", "无法读取更新"));
                        return;
                    }
                    for (const auto &line : lines) {
                        const auto fields = line.simplified().split(' ');
                        if (fields.size() >= 2 && fields[0].contains('/'))
                            upgradeVersions.insert(fields[0].section('/', 0, 0), fields[1]);
                    }
                    loadApps(wantedPage, true);
                });
                connect(query, &QProcess::errorOccurred, this, [this, query, serial](QProcess::ProcessError error) {
                    if (error != QProcess::FailedToStart) return;
                    query->deleteLater();
                    if (serial == generation)
                        setStatus(label("Could not read updates", "Không đọc được bản cập nhật", "无法读取更新"));
                });
                query->start("/usr/bin/apt", {"list", "--upgradable"});
                return;
            }
            auto *listing = new QProcess(this);
            connect(listing, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                    [this, listing, serial, drivers, updates, wantedPage](int code, QProcess::ExitStatus exitStatus) {
                const auto lines = QString::fromUtf8(listing->readAllStandardOutput()).split('\n');
                listing->deleteLater();
                if (serial != generation) return;
                apps.clear();
                if (code != 0 || exitStatus != QProcess::NormalExit) {
                    setStatus(label("Could not read installed packages", "Không đọc được gói đã cài",
                                         "无法读取已安装的软件包"));
                    if (checkCatalogue) QCoreApplication::exit(1);
                    return;
                }
                for (const auto &line : lines) {
                    const auto fields = line.split('\t');
                    if (fields.size() != 5 || fields[2] != "installed") continue;
                    const auto package = fields[0].section(':', 0, 0);
                    if (!validPackage(package) || (updates && !upgradeVersions.contains(package))) continue;
                    const bool driver = package.endsWith("-dkms") || package.startsWith("printer-driver-") ||
                                        fields[4].section('/', -1) == "firmware";
                    auto addInstalled = [&](const QString &name, const QString &summary, const QIcon &icon) {
                        auto *item = new QListWidgetItem(name + "\n" + summary, &apps);
                        item->setData(Qt::UserRole, package);
                        item->setData(Qt::UserRole + 5, updates ? upgradeVersions.value(package) : fields[1]);
                        item->setData(Qt::UserRole + 7, fields[1]);
                        item->setData(Qt::UserRole + 6, locale.formattedDataSize(fields[3].toLongLong() * 1024));
                        item->setIcon(icon);
                        item->setCheckState(Qt::Unchecked);
                        item->setSizeHint(QSize(0, 59));
                    };
                    if (drivers) {
                        if (driver) addInstalled(package, updates ? fields[1] : QString(),
                                                 QIcon(":/image/driver_icon.png"));
                        continue;
                    }
                    if (driver) continue;
                    QFile files(QStringLiteral("/var/lib/dpkg/info/") + fields[0] + ".list");
                    if (!files.open(QIODevice::ReadOnly)) continue;
                    for (const auto &path : QString::fromUtf8(files.readAll()).split('\n')) {
                        if (!path.startsWith("/usr/share/applications/") || !path.endsWith(".desktop")) continue;
                        if (!QFile::exists(path)) continue;
                        QSettings desktop(path, QSettings::IniFormat);
                        desktop.setIniCodec("UTF-8");
                        desktop.beginGroup("Desktop Entry");
                        if (desktop.value("Type").toString() != "Application" ||
                            desktop.value("NoDisplay").toBool() || desktop.value("Hidden").toBool()) continue;
                        const auto language = locale.name().section('_', 0, 0);
                        const auto name = desktop.value("Name[" + locale.name() + "]",
                            desktop.value("Name[" + language + "]", desktop.value("Name", package))).toString();
                        const auto summary = desktop.value("Comment[" + locale.name() + "]",
                            desktop.value("Comment[" + language + "]", desktop.value("Comment"))).toString().simplified();
                        const auto icon = desktop.value("Icon").toString();
                        addInstalled(name, summary, QDir::isAbsolutePath(icon) ? QIcon(icon) :
                            QIcon::fromTheme(icon, style()->standardIcon(QStyle::SP_FileIcon)));
                        break;
                    }
                }
                apps.sortItems();
                const int total = apps.count();
                totalPages = qMax(1, (total + 4) / 5);
                page = qBound(1, wantedPage, totalPages);
                for (int i = total - 1; i >= 0; --i)
                    if (i < (page - 1) * 5 || i >= page * 5) delete apps.takeItem(i);
                selectMyPage.setChecked(false);
                myTotal.setText(label("Total: %1", "Tổng: %1", "共 %1").arg(total));
                updateGroupPages();
                groupPages->setEnabled(true);
                updatePagination();
                apps.scrollToTop();
                setStatus(apps.count() ? QString() : label("No installed applications",
                          "Không có ứng dụng đã cài", "没有已安装的应用"));
                if (checkCatalogue) {
                    qInfo("%s: %d installed applications, page %d of %d", qPrintable(heading.text()), total, page, totalPages);
                    QCoreApplication::exit(apps.count() > 0 ? 0 : 1);
                }
            });
            connect(listing, &QProcess::errorOccurred, this, [this, listing, serial](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart) return;
                listing->deleteLater();
                if (serial == generation)
                    setStatus(label("Could not read installed packages", "Không đọc được gói đã cài",
                                         "无法读取已安装的软件包"));
                if (checkCatalogue) QCoreApplication::exit(1);
            });
            listing->start("/usr/bin/dpkg-query", {"-W", "-f=${binary:Package}\\t${Version}\\t${db:Status-Status}\\t${Installed-Size}\\t${Section}\\n"});
            return;
        }
        QUrlQuery query;
        const bool hot = sections.currentIndex() == 1;
        const bool drivers = sections.currentIndex() == 2;
        if (drivers) {
            heading.setText(driverCategoryTitle.isEmpty() ? sections.currentText() : driverCategoryTitle);
            driverTotal.clear();
            if (!driverCategory.isEmpty()) query.addQueryItem("categoryId", driverCategory);
        }
        query.addQueryItem("pageNo", QString::number(wantedPage));
        query.addQueryItem("pageSize", featuredGroup() ? "1" : "20");
        if (sections.currentIndex() == 0) query.addQueryItem("categoryId", categories.currentData().toString());
        if (!hot) query.addQueryItem("keyword", search.text().trimmed());
        if (hot && hotPage == HotPage::Recent) query.addQueryItem("sort", "1");
        QString endpoint = "software/queryPageListByCategoryId";
        if (hot && hotPage == HotPage::Popular) {
            endpoint = "software/group/querySoftwarePageListByGroupId";
            query.addQueryItem("groupId", popularGroupId());
        }
        if (drivers) endpoint = "drive/driveInfo/queryPageListByCategoryId";
        if (sections.currentIndex() > 3) {
            endpoint = "software/group/querySoftwarePageListByGroupId";
            query.addQueryItem("groupId", sections.currentData().toString());
            query.removeAllQueryItems("keyword");
        }
        request(endpoint, query,
                [this, serial, wantedPage, hot, drivers](const QJsonValue &result) {
            if (serial != generation) return;
            hotBanner = nullptr;
            apps.clear();
            if (!result.isObject()) {
                groupPages->setEnabled(true);
                setStatus(label("Could not load applications", "Không tải được danh sách ứng dụng",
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
            totalPages = pages;
            const auto entries = data.value("records").toArray();
            if (featuredGroup()) addGroupHeader();
            appendApps(entries, serial, drivers, drivers ? 59 : hot || featuredGroup() ? 65 : 84);
            if (drivers)
                driverTotal.setText(label("Total: %1", "Tổng: %1", "共 %1").arg(data.value("total").toInt()));
            if (featuredGroup() || drivers) updateGroupPages();
            groupPages->setEnabled(true);
            apps.scrollToTop();
            setStatus(apps.count() ? QString() :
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
    const bool preview = app.arguments().contains(QStringLiteral("--preview"));
    app.setDesktopFileName(preview ? QStringLiteral("vos-store-preview") : QStringLiteral("vos-appstore"));
    app.setWindowIcon(QIcon(QStringLiteral("/usr/share/pixmaps/cdos-appstore.png")));
    const QStringList checks{"--check-catalogue", "--check-hot-apps", "--check-drivers", "--check-my-apps"};
    int checkSection = -1;
    for (int i = 0; i < checks.size(); ++i)
        if (app.arguments().contains(checks.at(i))) { checkSection = i; break; }
    AllApps window(checkSection);
    if (checkSection >= 0) return app.exec();
    if (preview) window.setWindowTitle(QStringLiteral("VOS Store (Preview)"));
    const QRect available = window.screen()->availableGeometry();
    const QSize limit = available.size() - QSize(32, 24);
    const auto size = QSize(768, 528).boundedTo(limit).expandedTo(window.minimumSize());
    QRect geometry(QPoint(), size);
    geometry.moveCenter(available.center());
    window.openInNormalWindow(geometry);
    return app.exec();
}
