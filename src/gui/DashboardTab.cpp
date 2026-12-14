#include "DashboardTab.h"
#include "BannerWidget.h"
#include "ChartWidget.h"
#include "GuiCommon.h"
#include "datastructures/StringUtil.h"

#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QStyle>
#include <QTime>
#include <QVBoxLayout>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>

namespace gui {

// ------------------------------------------------------------------ sparkline
// Tiny trend line inside a KPI card (6 monthly values).
class Sparkline : public QWidget {
public:
    explicit Sparkline(QWidget* parent = nullptr) : QWidget(parent), n_(0) {
        setFixedSize(84, 36);
        for (int i = 0; i < 6; ++i) v_[i] = 0;
    }
    void setValues(const double* values, int n) {
        n_ = std::min(n, 6);
        for (int i = 0; i < n_; ++i) v_[i] = values[i];
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        if (n_ < 2) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        double lo = v_[0], hi = v_[0];
        for (int i = 1; i < n_; ++i) { lo = std::min(lo, v_[i]); hi = std::max(hi, v_[i]); }
        const double span = (hi - lo) > 0 ? (hi - lo) : 1.0;
        const QRectF r(3, 5, width() - 6, height() - 10);
        QPointF pts[6];
        for (int i = 0; i < n_; ++i)
            pts[i] = QPointF(r.left() + r.width() * i / (n_ - 1),
                             (hi - lo) > 0 ? r.bottom() - (v_[i] - lo) / span * r.height() : r.center().y());
        QPainterPath line;
        line.moveTo(pts[0]);
        for (int i = 1; i < n_; ++i) {
            const double mx = (pts[i - 1].x() + pts[i].x()) / 2;
            line.cubicTo(QPointF(mx, pts[i - 1].y()), QPointF(mx, pts[i].y()), pts[i]);
        }
        QPainterPath area = line;
        area.lineTo(pts[n_ - 1].x(), height());
        area.lineTo(pts[0].x(), height());
        area.closeSubpath();
        QLinearGradient g(0, 0, 0, height());
        g.setColorAt(0, QColor(201, 138, 75, 70));
        g.setColorAt(1, QColor(201, 138, 75, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawPath(area);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#b8743a"), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(line);
    }

private:
    double v_[6];
    int    n_;
};

namespace {

QString money(double v) { return "Rs " + QLocale(QLocale::English).toString(v, 'f', 0); }

void repolish(QWidget* w) {
    w->style()->unpolish(w);
    w->style()->polish(w);
}

// "up 12%" / "down 5%" compared with the month before
void setChange(QLabel* l, double prev, double cur) {
    QString text, trend;
    if (prev <= 0 && cur <= 0)  { text = QString::fromUtf8("\xE2\x80\x93"); trend = "flat"; }
    else if (prev <= 0)         { text = "new"; trend = "up"; }
    else {
        const double pct = (cur - prev) / prev * 100.0;
        text  = QString::fromUtf8(pct >= 0 ? "\xE2\x86\x91 " : "\xE2\x86\x93 ")
              + QString::number(std::fabs(pct), 'f', 0) + "%";
        trend = pct >= 0 ? "up" : "down";
    }
    l->setText(text);
    l->setProperty("trend", trend);
    repolish(l);
}

QString timeAgo(std::time_t t) {
    const long long secs = static_cast<long long>(std::time(nullptr)) - static_cast<long long>(t);
    if (secs < 60)        return "just now";
    if (secs < 3600)      return QString("%1 min ago").arg(secs / 60);
    if (secs < 86400)     return QString("%1 h ago").arg(secs / 3600);
    if (secs < 86400 * 7) return QString("%1 d ago").arg(secs / 86400);
    return QDateTime::fromSecsSinceEpoch(static_cast<qint64>(t)).toString("d MMM yyyy");
}

QFrame* makeCard(QVBoxLayout** layoutOut) {
    auto* card = new QFrame;
    card->setObjectName("card");
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(16, 10, 16, 10);
    lay->setSpacing(6);
    *layoutOut = lay;
    return card;
}

QLabel* heading(const QString& text) {
    auto* l = new QLabel(text);
    l->setObjectName("cardHeading");
    return l;
}

QPushButton* linkButton(const QString& text) {
    auto* b = new QPushButton(text);
    b->setObjectName("linkBtn");
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

// Lightweight manual chained hash map (zero STL containers) used only during
// refresh() so customer/top-seller aggregation runs in O(n) instead of O(n^2).
class HashCounter {
public:
    struct Entry {
        std::string  display;
        int          count;
        unsigned int monthMask;
        Entry*       next;
    };

    HashCounter() {
        for (int i = 0; i < kBuckets; ++i) buckets_[i] = nullptr;
    }
    ~HashCounter() {
        for (int i = 0; i < kBuckets; ++i) {
            Entry* cur = buckets_[i];
            while (cur != nullptr) {
                Entry* doomed = cur;
                cur = cur->next;
                delete doomed;
            }
        }
    }
    HashCounter(const HashCounter&) = delete;
    HashCounter& operator=(const HashCounter&) = delete;

    Entry* findOrInsert(const std::string& key) {
        const std::size_t idx = hashKey(key) % kBuckets;
        for (Entry* cur = buckets_[idx]; cur != nullptr; cur = cur->next) {
            if (cn::util::equalsIgnoreCase(cur->display, key)) return cur;
        }
        auto* e = new Entry{key, 0, 0u, buckets_[idx]};
        buckets_[idx] = e;
        return e;
    }

    template <class Fn>
    void forEach(Fn&& fn) const {
        for (int i = 0; i < kBuckets; ++i) {
            for (Entry* cur = buckets_[i]; cur != nullptr; cur = cur->next) fn(*cur);
        }
    }

private:
    static const int kBuckets = 64;
    Entry* buckets_[kBuckets];

    static std::size_t hashKey(const std::string& s) {
        std::size_t h = 2166136261u;
        for (unsigned char ch : s) {
            h ^= static_cast<unsigned char>(std::tolower(ch));
            h *= 16777619u;
        }
        return h;
    }
};

} // namespace

DashboardTab::DashboardTab(const cn::OrderList& orders, const cn::MenuList& menu,
                           const cn::BaristaList& baristas, const cn::InventoryList& inventory,
                           QWidget* parent)
    : QWidget(parent), orders_(orders), menu_(menu), baristas_(baristas), inventory_(inventory) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);

    auto* page = new QWidget;
    page->setObjectName("dashPage");
    page->setAttribute(Qt::WA_StyledBackground, true);
    scroll->setWidget(page);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 8, 0);
    root->setSpacing(12);

    // ---- hero: welcome banner
    auto* hero = new BannerWidget;
    hero->setFixedHeight(108);
    auto* heroLay = new QVBoxLayout(hero);
    heroLay->setContentsMargins(28, 8, 28, 8);
    auto* heroTitle = new QLabel("Welcome back, Admin!");
    heroTitle->setObjectName("heroTitle");
    auto* heroSub = new QLabel("Here's what's happening at Cafe Noir today.");
    heroSub->setObjectName("heroSub");
    auto* datePill = new QLabel(QDate::currentDate().toString("MMM d, yyyy"));
    datePill->setObjectName("datePill");
    auto* dateRow = new QHBoxLayout;
    dateRow->addWidget(datePill);
    dateRow->addStretch(1);
    heroLay->addStretch(1);
    heroLay->addWidget(heroTitle);
    heroLay->addWidget(heroSub);
    heroLay->addSpacing(4);
    heroLay->addLayout(dateRow);
    heroLay->addStretch(1);
    root->addWidget(hero);

    // ---- KPI cards
    auto makeKpi = [&](QHBoxLayout* row, Icon icon, const QString& title) {
        auto* card = new QFrame;
        card->setObjectName("kpi");
        auto* g = new QGridLayout(card);
        g->setContentsMargins(14, 8, 10, 8);
        g->setHorizontalSpacing(12);
        g->setVerticalSpacing(2);
        auto* ic = new QLabel;
        ic->setPixmap(lineIcon(icon, QColor("#a8693a"), 30));
        ic->setFixedSize(34, 34);
        auto* t = new QLabel(title);
        t->setObjectName("kpiTitle");
        auto* v = new QLabel("-");
        v->setObjectName("kpiValue");
        auto* ch = new QLabel;
        ch->setObjectName("kpiChange");
        auto* sp = new Sparkline;
        auto* valueRow = new QHBoxLayout;
        valueRow->setSpacing(8);
        valueRow->addWidget(v);
        valueRow->addWidget(ch);
        valueRow->addStretch(1);
        g->addWidget(ic, 0, 0, 2, 1, Qt::AlignTop);
        g->addWidget(t, 0, 1);
        g->addLayout(valueRow, 1, 1);
        g->addWidget(sp, 0, 2, 2, 1, Qt::AlignRight | Qt::AlignBottom);
        g->setColumnStretch(1, 1);
        row->addWidget(card, 1);
        return Kpi{v, ch, sp};
    };
    auto* kpiRow = new QHBoxLayout;
    kpiRow->setSpacing(12);
    kOrders_    = makeKpi(kpiRow, Icon::Bag,    "Total Orders");
    kSales_     = makeKpi(kpiRow, Icon::Dollar, "Completed Sales");
    kCustomers_ = makeKpi(kpiRow, Icon::People, "Total Customers");
    kAvg_       = makeKpi(kpiRow, Icon::Star,   "Avg. Served Value");
    root->addLayout(kpiRow);

    // ---- live operations strip (order statuses, low stock, baristas on duty)
    QVBoxLayout* opsLay = nullptr;
    QFrame* opsCard = makeCard(&opsLay);
    auto* opsRow = new QHBoxLayout;
    opsRow->setSpacing(10);

    auto makeStatPill = [&](const QString& statusProp) {
        auto* lbl = new QLabel;
        lbl->setObjectName("pill");
        lbl->setProperty("status", statusProp);
        lbl->setAlignment(Qt::AlignCenter);
        return lbl;
    };
    stPending_   = makeStatPill("Pending");
    stPreparing_ = makeStatPill("Preparing");
    stReady_     = makeStatPill("Ready");
    stServed_    = makeStatPill("Served");
    stCancelled_ = makeStatPill("Cancelled");

    lowStockLabel_ = new QLabel("All Stocked");
    lowStockLabel_->setObjectName("pill");

    baristasOnDutyLabel_ = new QLabel("On Duty: -");
    baristasOnDutyLabel_->setObjectName("rowSub");

    opsRow->addWidget(stPending_);
    opsRow->addWidget(stPreparing_);
    opsRow->addWidget(stReady_);
    opsRow->addWidget(stServed_);
    opsRow->addWidget(stCancelled_);
    opsRow->addSpacing(8);
    opsRow->addWidget(lowStockLabel_);
    opsRow->addStretch(1);
    opsRow->addWidget(baristasOnDutyLabel_);
    opsLay->addLayout(opsRow);
    root->addWidget(opsCard);

    // ---- sales overview + recent orders
    QVBoxLayout* lay = nullptr;
    QFrame* salesCard = makeCard(&lay);
    auto* salesHead = new QHBoxLayout;
    salesHead->addWidget(heading("Sales Overview"));
    salesHead->addStretch(1);
    metricBox_ = new QComboBox;
    metricBox_->setObjectName("smallCombo");
    metricBox_->addItems({"Revenue", "Orders"});
    rangeBox_ = new QComboBox;
    rangeBox_->setObjectName("smallCombo");
    rangeBox_->addItems({"Last 7 Days", "Last 30 Days", "Last 6 Months"});
    salesHead->addWidget(metricBox_);
    salesHead->addWidget(rangeBox_);
    lay->addLayout(salesHead);
    salesChart_ = new ChartWidget(ChartWidget::Line);
    salesChart_->setMinimumHeight(110);
    lay->addWidget(salesChart_, 1);
    connect(metricBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { refresh(); });
    connect(rangeBox_,  QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { refresh(); });

    QFrame* recentCard = makeCard(&lay);
    auto* recentHead = new QHBoxLayout;
    recentHead->addWidget(heading("Recent Orders"));
    recentHead->addStretch(1);
    auto* viewAllOrders = linkButton(QString::fromUtf8("View All  \xE2\x86\x92"));
    connect(viewAllOrders, &QPushButton::clicked, this, &DashboardTab::viewAllOrdersRequested);
    recentHead->addWidget(viewAllOrders);
    lay->addLayout(recentHead);
    for (int i = 0; i < 4; ++i) {
        RecentRow& r = recent_[i];
        r.row = new QWidget;
        r.row->setObjectName("listRow");
        r.row->setAttribute(Qt::WA_StyledBackground, true);
        auto* h = new QHBoxLayout(r.row);
        h->setContentsMargins(0, 3, 0, 3);
        h->setSpacing(10);
        r.thumb = new QLabel;
        r.thumb->setFixedSize(34, 34);
        r.name = new QLabel;
        r.name->setObjectName("rowName");
        r.sub = new QLabel;
        r.sub->setObjectName("rowSub");
        auto* texts = new QVBoxLayout;
        texts->setSpacing(0);
        texts->addWidget(r.name);
        texts->addWidget(r.sub);
        r.pill = new QLabel;
        r.pill->setObjectName("pill");
        r.pill->setAlignment(Qt::AlignCenter);
        r.pill->setMinimumWidth(78);
        h->addWidget(r.thumb);
        h->addLayout(texts, 1);
        h->addWidget(r.pill, 0, Qt::AlignVCenter);
        lay->addWidget(r.row);
    }
    recentEmpty_ = new QLabel("No orders yet. Place one on the Orders page.");
    recentEmpty_->setObjectName("emptyNote");
    recentEmpty_->setAlignment(Qt::AlignCenter);
    lay->addWidget(recentEmpty_);
    lay->addStretch(1);

    auto* row1 = new QHBoxLayout;
    row1->setSpacing(12);
    row1->addWidget(salesCard, 3);
    row1->addWidget(recentCard, 2);
    root->addLayout(row1, 1);

    // ---- top selling items + promo banner
    QFrame* topCard = makeCard(&lay);
    auto* topHead = new QHBoxLayout;
    topHead->addWidget(heading("Top Selling Items"));
    topHead->addStretch(1);
    auto* viewAllMenu = linkButton(QString::fromUtf8("View All  \xE2\x86\x92"));
    connect(viewAllMenu, &QPushButton::clicked, this, &DashboardTab::exploreMenuRequested);
    topHead->addWidget(viewAllMenu);
    lay->addLayout(topHead);
    for (int i = 0; i < 3; ++i) {
        TopRow& t = top_[i];
        t.row = new QWidget;
        auto* h = new QHBoxLayout(t.row);
        h->setContentsMargins(0, 2, 0, 2);
        h->setSpacing(10);
        t.thumb = new QLabel;
        t.thumb->setFixedSize(30, 30);
        t.name = new QLabel;
        t.name->setObjectName("rowName");
        t.name->setMinimumWidth(96);
        t.bar = new QProgressBar;
        t.bar->setObjectName("topBar");
        t.bar->setRange(0, 100);
        t.bar->setTextVisible(false);
        t.bar->setFixedHeight(6);
        t.pct = new QLabel;
        t.pct->setObjectName("rowSub");
        t.pct->setMinimumWidth(36);
        t.pct->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        h->addWidget(t.thumb);
        h->addWidget(t.name);
        h->addWidget(t.bar, 1);
        h->addWidget(t.pct);
        lay->addWidget(t.row);
    }
    topEmpty_ = new QLabel("Top sellers appear once orders come in.");
    topEmpty_->setObjectName("emptyNote");
    topEmpty_->setAlignment(Qt::AlignCenter);
    lay->addWidget(topEmpty_);
    lay->addStretch(1);

    // ---- payment methods breakdown
    QFrame* payCard = makeCard(&lay);
    auto* payHead = new QHBoxLayout;
    payHead->addWidget(heading("Payment Methods"));
    payHead->addStretch(1);
    payRatioLabel_ = new QLabel("0% Cash");
    payRatioLabel_->setObjectName("rowSub");
    payHead->addWidget(payRatioLabel_);
    lay->addLayout(payHead);

    auto* payBody = new QVBoxLayout;
    payBody->setSpacing(8);

    auto* cashRow = new QHBoxLayout;
    auto* cashLbl = new QLabel("Cash");
    cashLbl->setObjectName("rowName");
    payCashLabel_ = new QLabel("0 orders (Rs 0)");
    payCashLabel_->setObjectName("rowSub");
    cashRow->addWidget(cashLbl);
    cashRow->addStretch(1);
    cashRow->addWidget(payCashLabel_);
    payBody->addLayout(cashRow);

    payCashBar_ = new QProgressBar;
    payCashBar_->setObjectName("topBar");
    payCashBar_->setRange(0, 100);
    payCashBar_->setTextVisible(false);
    payCashBar_->setFixedHeight(6);
    payBody->addWidget(payCashBar_);

    auto* cardRow = new QHBoxLayout;
    auto* cardLbl = new QLabel("Card");
    cardLbl->setObjectName("rowName");
    payCardLabel_ = new QLabel("0 orders (Rs 0)");
    payCardLabel_->setObjectName("rowSub");
    cardRow->addWidget(cardLbl);
    cardRow->addStretch(1);
    cardRow->addWidget(payCardLabel_);
    payBody->addLayout(cardRow);

    payCardBar_ = new QProgressBar;
    payCardBar_->setObjectName("topBar");
    payCardBar_->setRange(0, 100);
    payCardBar_->setTextVisible(false);
    payCardBar_->setFixedHeight(6);
    payBody->addWidget(payCardBar_);

    lay->addLayout(payBody);
    lay->addStretch(1);

    auto* promo = new BannerWidget;
    promo->setMinimumHeight(140);
    auto* promoLay = new QVBoxLayout(promo);
    promoLay->setContentsMargins(28, 8, 28, 8);
    auto* promoTitle = new QLabel("Cafe Noir");
    promoTitle->setObjectName("promoTitle");
    auto* promoSub = new QLabel("More than just coffee...");
    promoSub->setObjectName("heroSub");
    auto* exploreBtn = new QPushButton(QString::fromUtf8("Explore Menu  \xE2\x86\x92"));
    exploreBtn->setObjectName("pillBtn");
    exploreBtn->setCursor(Qt::PointingHandCursor);
    connect(exploreBtn, &QPushButton::clicked, this, &DashboardTab::exploreMenuRequested);
    auto* btnRow = new QHBoxLayout;
    btnRow->addWidget(exploreBtn);
    btnRow->addStretch(1);
    promoLay->addStretch(1);
    promoLay->addWidget(promoTitle);
    promoLay->addWidget(promoSub);
    promoLay->addSpacing(4);
    promoLay->addLayout(btnRow);
    promoLay->addStretch(1);

    auto* row2 = new QHBoxLayout;
    row2->setSpacing(12);
    row2->addWidget(topCard, 3);
    row2->addWidget(payCard, 3);
    row2->addWidget(promo, 3);
    root->addLayout(row2);
}

void DashboardTab::refresh() {
    // ================= single O(n) walk over the order list =================
    double revenueM[kMonths];
    int    ordersM[kMonths];
    int    servedM[kMonths];
    int    customersM[kMonths];
    for (int i = 0; i < kMonths; ++i) {
        revenueM[i] = 0; ordersM[i] = 0; servedM[i] = 0; customersM[i] = 0;
    }
    double servedRevenue = 0;
    int distinctCustomers = 0;
    int nPending = 0, nPreparing = 0, nReady = 0, nServed = 0, nCancelled = 0;
    int totalItemsSold = 0;
    const cn::OrderNode* recent[4] = {nullptr, nullptr, nullptr, nullptr};   // pointers into the list, not copies
    HashCounter custCounter;
    HashCounter coffeeCounter;

    const QDate today = QDate::currentDate();
    auto monthIndex = [&](const cn::OrderNode& n) -> int {
        const QDate d = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(n.placedAt)).date();
        const int ago = (today.year() - d.year()) * 12 + (today.month() - d.month());
        return (ago >= 0 && ago < kMonths) ? kMonths - 1 - ago : -1;
    };

    orders_.traverse([&](const cn::OrderNode& n) {
        switch (n.status) {
            case cn::OrderStatus::Pending:   ++nPending;   break;
            case cn::OrderStatus::Preparing: ++nPreparing; break;
            case cn::OrderStatus::Ready:     ++nReady;     break;
            case cn::OrderStatus::Served:    ++nServed;    break;
            case cn::OrderStatus::Cancelled: ++nCancelled; break;
        }

        const int mi = monthIndex(n);
        if (mi >= 0) ++ordersM[mi];

        // Only Served orders count as completed sales and revenue.
        if (n.status == cn::OrderStatus::Served) {
            servedRevenue += n.amount;
            if (mi >= 0) {
                revenueM[mi] += n.amount;
                ++servedM[mi];
            }
        }

        HashCounter::Entry* ce = custCounter.findOrInsert(n.customer);
        if (ce->count == 0) ++distinctCustomers;
        ++ce->count;
        if (mi >= 0 && mi < 31) {
            const unsigned int bit = 1u << mi;
            if ((ce->monthMask & bit) == 0) {
                ce->monthMask |= bit;
                ++customersM[mi];
            }
        }

        if (n.status != cn::OrderStatus::Cancelled) {
            n.items.traverse([&](const cn::OrderItemNode& item) {
                HashCounter::Entry* ke = coffeeCounter.findOrInsert(item.name);
                ke->count += item.quantity;
                totalItemsSold += item.quantity;
            });
        }

        // keep the 4 newest orders (sorted, newest first)
        const cn::OrderNode* cur = &n;
        for (int j = 0; j < 4 && cur != nullptr; ++j) {
            if (recent[j] == nullptr || cur->placedAt > recent[j]->placedAt) std::swap(recent[j], cur);
        }
    });

    // ================= KPI cards =================
    const int count = orders_.count();
    double avgM[kMonths], ordersD[kMonths], customersD[kMonths];
    for (int i = 0; i < kMonths; ++i) {
        avgM[i] = servedM[i] > 0 ? revenueM[i] / servedM[i] : 0.0;
        ordersD[i] = ordersM[i];
        customersD[i] = customersM[i];
    }
    const int cur = kMonths - 1, prev = kMonths - 2;
    kOrders_.value->setText(QString::number(count));
    setChange(kOrders_.change, ordersM[prev], ordersM[cur]);
    kOrders_.spark->setValues(ordersD, kMonths);
    kSales_.value->setText(money(servedRevenue));
    setChange(kSales_.change, revenueM[prev], revenueM[cur]);
    kSales_.spark->setValues(revenueM, kMonths);
    kCustomers_.value->setText(QString::number(distinctCustomers));
    setChange(kCustomers_.change, customersM[prev], customersM[cur]);
    kCustomers_.spark->setValues(customersD, kMonths);
    kAvg_.value->setText(nServed > 0 ? money(servedRevenue / nServed) : QString("Rs 0"));
    setChange(kAvg_.change, avgM[prev], avgM[cur]);
    kAvg_.spark->setValues(avgM, kMonths);

    // ================= operations status strip =================
    stPending_->setText(QString("Pending: %1").arg(nPending));
    stPreparing_->setText(QString("Preparing: %1").arg(nPreparing));
    stReady_->setText(QString("Ready: %1").arg(nReady));
    stServed_->setText(QString("Served: %1").arg(nServed));
    stCancelled_->setText(QString("Cancelled: %1").arg(nCancelled));

    const int lowCount = inventory_.lowStockCount();
    const int outCount = inventory_.outOfStockCount();
    QStringList alertNames;
    inventory_.traverseForward([&](const cn::IngredientNode& ing) {
        if (ing.quantity <= ing.minStock + 1e-9) alertNames << toQ(ing.name);
    });
    if (outCount > 0) {
        lowStockLabel_->setText(QString("Stock Alert: %1 out, %2 low").arg(outCount).arg(lowCount));
        lowStockLabel_->setProperty("status", "Cancelled");
    } else if (lowCount > 0) {
        lowStockLabel_->setText(QString("Low Stock: %1 item(s)").arg(lowCount));
        lowStockLabel_->setProperty("status", "Pending");
    } else {
        lowStockLabel_->setText("Inventory: All Stocked");
        lowStockLabel_->setProperty("status", "Served");
    }
    lowStockLabel_->setToolTip(alertNames.isEmpty() ? QString("All ingredients above minimum stock.")
                                                    : QString("Low/Out: ") + alertNames.join(", "));
    repolish(lowStockLabel_);

    const QTime nowTime = QTime::currentTime();
    QStringList onShift;
    baristas_.traverse([&](const cn::BaristaNode& b, bool) {
        if (cn::BaristaList::isTimeInShift(b.shiftStart, b.shiftEnd, nowTime.hour(), nowTime.minute())) {
            onShift << toQ(b.name);
        }
    });
    const cn::BaristaNode* nextDuty = baristas_.duty();
    const QString dutyName = nextDuty ? toQ(nextDuty->name) : QString("-");
    const QString shiftStr = onShift.isEmpty() ? QString("None") : onShift.join(", ");
    baristasOnDutyLabel_->setText(QString("On Duty: %1   |   Next: %2").arg(shiftStr, dutyName));

    // ================= sales overview chart =================
    const int range = rangeBox_->currentIndex();               // 0 = 7 days, 1 = 30 days, 2 = 6 months
    const bool revenueMetric = (metricBox_->currentIndex() == 0);
    const int n = (range == 0) ? 7 : (range == 1) ? 30 : kMonths;
    double series[ChartWidget::kMaxPoints];
    for (int i = 0; i < ChartWidget::kMaxPoints; ++i) series[i] = 0;
    orders_.traverse([&](const cn::OrderNode& o) {
        if (revenueMetric && o.status != cn::OrderStatus::Served) return;
        if (!revenueMetric && o.status == cn::OrderStatus::Cancelled) return;
        const QDate d = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(o.placedAt)).date();
        const int ago = (range < 2) ? int(d.daysTo(today))
                                    : (today.year() - d.year()) * 12 + (today.month() - d.month());
        if (ago >= 0 && ago < n) series[n - 1 - ago] += revenueMetric ? o.amount : 1.0;
    });
    const QLocale english(QLocale::English);
    salesChart_->setPrefix(revenueMetric ? "Rs " : "");
    salesChart_->clearData();
    for (int i = 0; i < n; ++i) {
        QString label;
        if (range < 2) {
            const QDate day = today.addDays(-(n - 1 - i));
            label = (range == 0) ? english.dayName(day.dayOfWeek(), QLocale::ShortFormat) : day.toString("d MMM");
        } else {
            label = english.monthName(today.addMonths(-(n - 1 - i)).month(), QLocale::ShortFormat);
        }
        salesChart_->addPoint(label, series[i]);
    }

    // ================= recent orders =================
    recentEmpty_->setVisible(recent[0] == nullptr);
    for (int i = 0; i < 4; ++i) {
        RecentRow& r = recent_[i];
        r.row->setVisible(recent[i] != nullptr);
        if (recent[i] == nullptr) continue;
        const cn::OrderNode& o = *recent[i];
        const cn::MenuNode* item = menu_.search(o.coffee);
        QString thumbPath = item ? toQ(item->imagePath) : QString();
        if (thumbPath.isEmpty() && !o.items.isEmpty()) {
            o.items.traverse([&](const cn::OrderItemNode& line) {
                if (thumbPath.isEmpty()) {
                    if (const cn::MenuNode* m = menu_.search(line.name)) thumbPath = toQ(m->imagePath);
                }
            });
        }
        r.thumb->setPixmap(menuThumb(toQ(o.coffee), thumbPath, 34));
        r.name->setText((o.items.lineCount() <= 1 && o.quantity > 1)
                            ? QString("%1 x%2").arg(toQ(o.coffee)).arg(o.quantity)
                            : toQ(o.coffee));
        r.sub->setText(QString("#%1  \xE2\x80\xA2  %2  \xE2\x80\xA2  %3")
                           .arg(o.orderId).arg(toQ(o.customer), timeAgo(o.placedAt)));
        r.pill->setText(toQ(cn::statusToString(o.status)));
        r.pill->setProperty("status", toQ(cn::statusToString(o.status)));
        repolish(r.pill);
    }

    // ================= top selling items =================
    const HashCounter::Entry* top[3] = {nullptr, nullptr, nullptr};
    int topCount[3] = {0, 0, 0};
    coffeeCounter.forEach([&](const HashCounter::Entry& e) {
        if (e.count <= 0) return;
        const HashCounter::Entry* entry = &e;
        int c = e.count;
        for (int j = 0; j < 3 && entry != nullptr; ++j) {
            if (top[j] == nullptr || c > topCount[j]) {
                std::swap(top[j], entry);
                std::swap(topCount[j], c);
            }
        }
    });
    topEmpty_->setVisible(top[0] == nullptr);
    for (int i = 0; i < 3; ++i) {
        TopRow& t = top_[i];
        t.row->setVisible(top[i] != nullptr);
        if (top[i] == nullptr) continue;
        const int pct = totalItemsSold > 0 ? int(std::lround(100.0 * topCount[i] / totalItemsSold)) : 0;
        const cn::MenuNode* item = menu_.search(top[i]->display);
        const QString displayName = item ? toQ(item->name) : toQ(top[i]->display);
        t.thumb->setPixmap(menuThumb(displayName, item ? toQ(item->imagePath) : QString(), 30));
        t.name->setText(displayName);
        t.bar->setValue(pct);
        t.pct->setText(QString("%1%").arg(pct));
    }

    // ================= payment methods breakdown =================
    int nCash = 0, nCard = 0;
    double cashAmount = 0.0, cardAmount = 0.0;
    orders_.traverse([&](const cn::OrderNode& o) {
        if (o.paymentStatus == cn::PaymentStatus::Paid && o.status != cn::OrderStatus::Cancelled) {
            if (o.paymentMethod == cn::PaymentMethod::Cash) {
                ++nCash;
                cashAmount += o.amount;
            } else {
                ++nCard;
                cardAmount += o.amount;
            }
        }
    });

    const double totalAmount = cashAmount + cardAmount;
    const int totalPaid = nCash + nCard;
    int cashPct = 0;
    int cardPct = 0;
    if (totalAmount > 1e-6) {
        cashPct = int(std::lround(100.0 * cashAmount / totalAmount));
        cardPct = 100 - cashPct;
    } else if (totalPaid > 0) {
        cashPct = int(std::lround(100.0 * nCash / totalPaid));
        cardPct = 100 - cashPct;
    }
    payCashLabel_->setText(QString("%1 orders (%2)").arg(nCash).arg(money(cashAmount)));
    payCardLabel_->setText(QString("%1 orders (%2)").arg(nCard).arg(money(cardAmount)));
    payCashBar_->setValue(cashPct);
    payCardBar_->setValue(cardPct);
    payRatioLabel_->setText(totalPaid > 0
        ? QString("%1% Cash / %2% Card").arg(cashPct).arg(cardPct)
        : QString("No paid orders"));
}

} // namespace gui
