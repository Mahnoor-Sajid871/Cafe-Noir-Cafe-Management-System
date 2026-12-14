#include "Analytics.h"
#include "StringUtil.h"

#include <cmath>
#include <cstdio>
#include <sstream>

namespace cn {

namespace {
inline std::string toLower(const std::string& s) {
    return util::toLowerCase(s);
}
} // namespace

// ---------------------------------------------------------------------------
// DateFilter helper
// ---------------------------------------------------------------------------
DateFilter DateFilter::makeAllTime() {
    DateFilter f;
    f.type = DateRangeType::AllTime;
    f.startTimestamp = 0;
    f.endTimestamp = 0;
    return f;
}

DateFilter DateFilter::makeToday(std::time_t now) {
    if (now == 0) now = std::time(nullptr);
    std::tm t = *std::localtime(&now);
    t.tm_hour = 0;
    t.tm_min = 0;
    t.tm_sec = 0;
    std::time_t start = std::mktime(&t);
    std::time_t end = start + 86400 - 1;

    DateFilter f;
    f.type = DateRangeType::Today;
    f.startTimestamp = start;
    f.endTimestamp = end;
    return f;
}

DateFilter DateFilter::makeLast7Days(std::time_t now) {
    if (now == 0) now = std::time(nullptr);
    std::tm t = *std::localtime(&now);
    t.tm_hour = 23;
    t.tm_min = 59;
    t.tm_sec = 59;
    std::time_t end = std::mktime(&t);
    std::time_t start = end - (7 * 86400) + 1;

    DateFilter f;
    f.type = DateRangeType::Last7Days;
    f.startTimestamp = start;
    f.endTimestamp = end;
    return f;
}

DateFilter DateFilter::makeThisMonth(std::time_t now) {
    if (now == 0) now = std::time(nullptr);
    std::tm t = *std::localtime(&now);
    t.tm_mday = 1;
    t.tm_hour = 0;
    t.tm_min = 0;
    t.tm_sec = 0;
    std::time_t start = std::mktime(&t);

    // End of current month
    if (t.tm_mon == 11) {
        t.tm_year += 1;
        t.tm_mon = 0;
    } else {
        t.tm_mon += 1;
    }
    std::time_t end = std::mktime(&t) - 1;

    DateFilter f;
    f.type = DateRangeType::ThisMonth;
    f.startTimestamp = start;
    f.endTimestamp = end;
    return f;
}

DateFilter DateFilter::makeThisYear(std::time_t now) {
    if (now == 0) now = std::time(nullptr);
    std::tm t = *std::localtime(&now);
    t.tm_mon = 0;
    t.tm_mday = 1;
    t.tm_hour = 0;
    t.tm_min = 0;
    t.tm_sec = 0;
    std::time_t start = std::mktime(&t);

    t.tm_year += 1;
    std::time_t end = std::mktime(&t) - 1;

    DateFilter f;
    f.type = DateRangeType::ThisYear;
    f.startTimestamp = start;
    f.endTimestamp = end;
    return f;
}

DateFilter DateFilter::makeCustom(std::time_t start, std::time_t end) {
    DateFilter f;
    f.type = DateRangeType::Custom;
    f.startTimestamp = start;
    f.endTimestamp = end;
    return f;
}

// ---------------------------------------------------------------------------
// ProductSaleList
// ---------------------------------------------------------------------------
ProductSaleNode::ProductSaleNode(std::string n, std::string cat)
    : name(std::move(n)), category(std::move(cat)), next(nullptr) {}

ProductSaleList::ProductSaleList() : head_(nullptr), size_(0) {}

ProductSaleList::~ProductSaleList() {
    clear();
}

void ProductSaleList::clear() {
    ProductSaleNode* cur = head_;
    while (cur != nullptr) {
        ProductSaleNode* nxt = cur->next;
        delete cur;
        cur = nxt;
    }
    head_ = nullptr;
    size_ = 0;
}

void ProductSaleList::swap(ProductSaleList& other) noexcept {
    ProductSaleNode* th = head_;
    head_ = other.head_;
    other.head_ = th;

    int ts = size_;
    size_ = other.size_;
    other.size_ = ts;
}

ProductSaleNode* ProductSaleList::findNode(const std::string& name) const {
    const std::string lower = toLower(name);
    ProductSaleNode* cur = head_;
    while (cur != nullptr) {
        if (toLower(cur->name) == lower) return cur;
        cur = cur->next;
    }
    return nullptr;
}

void ProductSaleList::addOrAggregate(const std::string& name, const std::string& category,
                                    int quantity, double revenue, double unitCost, bool costKnown) {
    ProductSaleNode* node = findNode(name);
    if (node == nullptr) {
        node = new ProductSaleNode(name, category.empty() ? "Coffee" : category);
        node->unitRecipeCost = unitCost;
        node->hasCostData = costKnown;
        // append to end
        if (head_ == nullptr) {
            head_ = node;
        } else {
            ProductSaleNode* cur = head_;
            while (cur->next != nullptr) cur = cur->next;
            cur->next = node;
        }
        ++size_;
    } else {
        if (category.length() > 0 && (node->category.empty() || node->category == "Coffee")) {
            node->category = category;
        }
        if (costKnown) {
            node->unitRecipeCost = unitCost;
            node->hasCostData = true;
        }
    }

    node->quantitySold += quantity;
    node->totalRevenue += revenue;
    if (node->hasCostData) {
        node->totalCost = node->quantitySold * node->unitRecipeCost;
        node->grossProfit = node->totalRevenue - node->totalCost;
    } else {
        node->totalCost = 0.0;
        node->grossProfit = node->totalRevenue;
    }
}

ProductSaleNode* ProductSaleList::sortList(
    ProductSaleNode* startNode,
    const std::function<bool(const ProductSaleNode*, const ProductSaleNode*)>& lessThan) {
    if (startNode == nullptr || startNode->next == nullptr) return startNode;

    // Insertion sort for singly-linked list
    ProductSaleNode* sorted = nullptr;
    ProductSaleNode* cur = startNode;
    while (cur != nullptr) {
        ProductSaleNode* nxt = cur->next;
        if (sorted == nullptr || !lessThan(sorted, cur)) {
            cur->next = sorted;
            sorted = cur;
        } else {
            ProductSaleNode* s = sorted;
            while (s->next != nullptr && lessThan(s->next, cur)) {
                s = s->next;
            }
            cur->next = s->next;
            s->next = cur;
        }
        cur = nxt;
    }
    return sorted;
}

void ProductSaleList::sortByQuantityDesc() {
    head_ = sortList(head_, [](const ProductSaleNode* a, const ProductSaleNode* b) {
        if (a->quantitySold != b->quantitySold) {
            return a->quantitySold > b->quantitySold;
        }
        if (std::fabs(a->totalRevenue - b->totalRevenue) > 1e-4) {
            return a->totalRevenue > b->totalRevenue;
        }
        return toLower(a->name) < toLower(b->name);
    });
}

void ProductSaleList::sortByRevenueDesc() {
    head_ = sortList(head_, [](const ProductSaleNode* a, const ProductSaleNode* b) {
        if (std::fabs(a->totalRevenue - b->totalRevenue) > 1e-4) {
            return a->totalRevenue > b->totalRevenue;
        }
        if (a->quantitySold != b->quantitySold) {
            return a->quantitySold > b->quantitySold;
        }
        return toLower(a->name) < toLower(b->name);
    });
}

void ProductSaleList::traverse(const std::function<void(const ProductSaleNode&)>& visit) const {
    ProductSaleNode* cur = head_;
    while (cur != nullptr) {
        visit(*cur);
        cur = cur->next;
    }
}

// ---------------------------------------------------------------------------
// CategorySaleList
// ---------------------------------------------------------------------------
CategorySaleNode::CategorySaleNode(std::string n)
    : name(std::move(n)), next(nullptr) {}

CategorySaleList::CategorySaleList() : head_(nullptr), size_(0) {}

CategorySaleList::~CategorySaleList() {
    clear();
}

void CategorySaleList::clear() {
    CategorySaleNode* cur = head_;
    while (cur != nullptr) {
        CategorySaleNode* nxt = cur->next;
        delete cur;
        cur = nxt;
    }
    head_ = nullptr;
    size_ = 0;
}

void CategorySaleList::swap(CategorySaleList& other) noexcept {
    CategorySaleNode* th = head_;
    head_ = other.head_;
    other.head_ = th;

    int ts = size_;
    size_ = other.size_;
    other.size_ = ts;
}

CategorySaleNode* CategorySaleList::findNode(const std::string& name) const {
    const std::string lower = toLower(name);
    CategorySaleNode* cur = head_;
    while (cur != nullptr) {
        if (toLower(cur->name) == lower) return cur;
        cur = cur->next;
    }
    return nullptr;
}

void CategorySaleList::addOrAggregate(const std::string& name, int quantity, double revenue) {
    if (name.empty()) return;
    CategorySaleNode* node = findNode(name);
    if (node == nullptr) {
        node = new CategorySaleNode(name);
        if (head_ == nullptr) {
            head_ = node;
        } else {
            CategorySaleNode* cur = head_;
            while (cur->next != nullptr) cur = cur->next;
            cur->next = node;
        }
        ++size_;
    }
    node->itemsSold += quantity;
    node->totalRevenue += revenue;
}

void CategorySaleList::sortByRevenueDesc() {
    if (head_ == nullptr || head_->next == nullptr) return;

    CategorySaleNode* sorted = nullptr;
    CategorySaleNode* cur = head_;
    while (cur != nullptr) {
        CategorySaleNode* nxt = cur->next;
        if (sorted == nullptr || sorted->totalRevenue < cur->totalRevenue) {
            cur->next = sorted;
            sorted = cur;
        } else {
            CategorySaleNode* s = sorted;
            while (s->next != nullptr && s->next->totalRevenue >= cur->totalRevenue) {
                s = s->next;
            }
            cur->next = s->next;
            s->next = cur;
        }
        cur = nxt;
    }
    head_ = sorted;
}

void CategorySaleList::traverse(const std::function<void(const CategorySaleNode&)>& visit) const {
    CategorySaleNode* cur = head_;
    while (cur != nullptr) {
        visit(*cur);
        cur = cur->next;
    }
}

// ---------------------------------------------------------------------------
// IngredientUsageList
// ---------------------------------------------------------------------------
IngredientUsageNode::IngredientUsageNode(std::string n, std::string u, double curStk, double minStk, double cpu)
    : name(std::move(n)), unit(std::move(u)), currentStock(curStk),
      minStock(minStk), totalConsumed(0.0), costPerUnit(cpu), totalUsageCost(0.0), next(nullptr) {}

IngredientUsageList::IngredientUsageList() : head_(nullptr), size_(0) {}

IngredientUsageList::~IngredientUsageList() {
    clear();
}

void IngredientUsageList::clear() {
    IngredientUsageNode* cur = head_;
    while (cur != nullptr) {
        IngredientUsageNode* nxt = cur->next;
        delete cur;
        cur = nxt;
    }
    head_ = nullptr;
    size_ = 0;
}

void IngredientUsageList::swap(IngredientUsageList& other) noexcept {
    IngredientUsageNode* th = head_;
    head_ = other.head_;
    other.head_ = th;

    int ts = size_;
    size_ = other.size_;
    other.size_ = ts;
}

IngredientUsageNode* IngredientUsageList::findNode(const std::string& name) const {
    const std::string lower = toLower(name);
    IngredientUsageNode* cur = head_;
    while (cur != nullptr) {
        if (toLower(cur->name) == lower) return cur;
        cur = cur->next;
    }
    return nullptr;
}

void IngredientUsageList::addOrAggregate(const std::string& name, const std::string& unit,
                                        double currentStock, double minStock,
                                        double consumed, double costPerUnit) {
    IngredientUsageNode* node = findNode(name);
    if (node == nullptr) {
        node = new IngredientUsageNode(name, unit, currentStock, minStock, costPerUnit);
        if (head_ == nullptr) {
            head_ = node;
        } else {
            IngredientUsageNode* cur = head_;
            while (cur->next != nullptr) cur = cur->next;
            cur->next = node;
        }
        ++size_;
    } else {
        node->currentStock = currentStock;
        node->minStock = minStock;
        if (costPerUnit > 0.0) node->costPerUnit = costPerUnit;
    }

    node->totalConsumed += consumed;
    node->totalUsageCost = node->totalConsumed * node->costPerUnit;
}

void IngredientUsageList::sortByConsumedDesc() {
    if (head_ == nullptr || head_->next == nullptr) return;

    IngredientUsageNode* sorted = nullptr;
    IngredientUsageNode* cur = head_;
    while (cur != nullptr) {
        IngredientUsageNode* nxt = cur->next;
        if (sorted == nullptr || sorted->totalConsumed < cur->totalConsumed) {
            cur->next = sorted;
            sorted = cur;
        } else {
            IngredientUsageNode* s = sorted;
            while (s->next != nullptr && s->next->totalConsumed >= cur->totalConsumed) {
                s = s->next;
            }
            cur->next = s->next;
            s->next = cur;
        }
        cur = nxt;
    }
    head_ = sorted;
}

void IngredientUsageList::traverse(const std::function<void(const IngredientUsageNode&)>& visit) const {
    IngredientUsageNode* cur = head_;
    while (cur != nullptr) {
        visit(*cur);
        cur = cur->next;
    }
}

// ---------------------------------------------------------------------------
// BaristaPerformanceList
// ---------------------------------------------------------------------------
BaristaPerformanceNode::BaristaPerformanceNode(std::string n, std::string start, std::string end, bool onDuty)
    : name(std::move(n)), shiftStart(std::move(start)), shiftEnd(std::move(end)),
      isOnDuty(onDuty), next(nullptr) {}

BaristaPerformanceList::BaristaPerformanceList() : head_(nullptr), size_(0) {}

BaristaPerformanceList::~BaristaPerformanceList() {
    clear();
}

void BaristaPerformanceList::clear() {
    BaristaPerformanceNode* cur = head_;
    while (cur != nullptr) {
        BaristaPerformanceNode* nxt = cur->next;
        delete cur;
        cur = nxt;
    }
    head_ = nullptr;
    size_ = 0;
}

void BaristaPerformanceList::swap(BaristaPerformanceList& other) noexcept {
    BaristaPerformanceNode* th = head_;
    head_ = other.head_;
    other.head_ = th;

    int ts = size_;
    size_ = other.size_;
    other.size_ = ts;
}

BaristaPerformanceNode* BaristaPerformanceList::findNode(const std::string& name) const {
    const std::string lower = toLower(name);
    BaristaPerformanceNode* cur = head_;
    while (cur != nullptr) {
        if (toLower(cur->name) == lower) return cur;
        cur = cur->next;
    }
    return nullptr;
}

void BaristaPerformanceList::recordOrder(const std::string& name, const std::string& start,
                                        const std::string& end, bool onDuty,
                                        bool isServed, bool isCancelled, double sales) {
    if (name.empty()) return;
    BaristaPerformanceNode* node = findNode(name);
    if (node == nullptr) {
        node = new BaristaPerformanceNode(name, start, end, onDuty);
        if (head_ == nullptr) {
            head_ = node;
        } else {
            BaristaPerformanceNode* cur = head_;
            while (cur->next != nullptr) cur = cur->next;
            cur->next = node;
        }
        ++size_;
    } else {
        if (!start.empty()) node->shiftStart = start;
        if (!end.empty()) node->shiftEnd = end;
        node->isOnDuty = onDuty;
    }

    ++node->totalOrders;
    if (isServed) {
        ++node->servedOrders;
        node->totalSales += sales;
    }
    if (isCancelled) {
        ++node->cancelledOrders;
    }
}

void BaristaPerformanceList::sortBySalesDesc() {
    if (head_ == nullptr || head_->next == nullptr) return;

    BaristaPerformanceNode* sorted = nullptr;
    BaristaPerformanceNode* cur = head_;
    while (cur != nullptr) {
        BaristaPerformanceNode* nxt = cur->next;
        if (sorted == nullptr || sorted->totalSales < cur->totalSales) {
            cur->next = sorted;
            sorted = cur;
        } else {
            BaristaPerformanceNode* s = sorted;
            while (s->next != nullptr && s->next->totalSales >= cur->totalSales) {
                s = s->next;
            }
            cur->next = s->next;
            s->next = cur;
        }
        cur = nxt;
    }
    head_ = sorted;
}

void BaristaPerformanceList::traverse(const std::function<void(const BaristaPerformanceNode&)>& visit) const {
    BaristaPerformanceNode* cur = head_;
    while (cur != nullptr) {
        visit(*cur);
        cur = cur->next;
    }
}

// ---------------------------------------------------------------------------
// Analytics Computation Engine
// ---------------------------------------------------------------------------
bool Analytics::calculateRecipeCost(const MenuList& menu,
                                    const InventoryList& inventory,
                                    const std::string& menuItemName,
                                    double& outCost) {
    outCost = 0.0;
    const MenuNode* mNode = menu.search(menuItemName);
    if (mNode == nullptr || mNode->recipeHead == nullptr) {
        return false;
    }

    bool allKnown = true;
    int ingredientCount = 0;
    menu.traverseRecipe(menuItemName, [&](const RecipeItemNode& r) {
        ++ingredientCount;
        const IngredientNode* ing = inventory.search(r.ingredient);
        if (ing != nullptr && ing->costPerUnit > 0.0) {
            outCost += r.amountPerUnit * ing->costPerUnit;
        } else {
            allKnown = false;
        }
    });

    return allKnown && (ingredientCount > 0);
}

SalesSummary Analytics::computeSalesSummary(const OrderList& orders,
                                            const MenuList& menu,
                                            const InventoryList& inventory,
                                            const DateFilter& filter) {
    SalesSummary s;
    bool hasAnyCost = false;
    bool allOrdersHadFullCost = true;

    orders.traverse([&](const OrderNode& o) {
        if (!filter.matches(o.placedAt)) return;

        ++s.totalOrders;
        if (o.status == OrderStatus::Served) {
            ++s.completedOrders;
        } else if (o.status == OrderStatus::Cancelled) {
            ++s.cancelledOrders;
        } else {
            ++s.inProgressOrders;
        }

        const bool isCancelled = (o.status == OrderStatus::Cancelled);
        const bool isPaid = (o.paymentStatus == PaymentStatus::Paid);

        if (isPaid && !isCancelled) {
            ++s.paidOrdersCount;
            s.totalPaidRevenue += o.amount;
            s.totalPaidSubtotal += o.subtotal;
            s.totalPaidTax += o.taxAmount;

            if (o.paymentMethod == PaymentMethod::Cash) {
                ++s.cashOrdersCount;
                s.cashPaidAmount += o.amount;
            } else {
                ++s.cardOrdersCount;
                s.cardPaidAmount += o.amount;
            }

            // Recipe cost calculation
            double orderCost = 0.0;
            bool orderCostKnown = true;

            if (o.items.isEmpty()) {
                double unitCost = 0.0;
                if (calculateRecipeCost(menu, inventory, o.coffee, unitCost)) {
                    orderCost += unitCost * o.quantity;
                    hasAnyCost = true;
                } else {
                    orderCostKnown = false;
                }
            } else {
                o.items.traverse([&](const OrderItemNode& item) {
                    double unitCost = 0.0;
                    if (calculateRecipeCost(menu, inventory, item.name, unitCost)) {
                        orderCost += unitCost * item.quantity;
                        hasAnyCost = true;
                    } else {
                        orderCostKnown = false;
                    }
                });
            }

            s.totalCostOfGoodsSold += orderCost;
            if (!orderCostKnown) allOrdersHadFullCost = false;
        } else if (!isCancelled) {
            ++s.unpaidOrdersCount;
            s.totalUnpaidAmount += o.amount;
        }
    });

    s.hasAnyCostData = hasAnyCost;
    s.hasFullCostData = (s.paidOrdersCount > 0) && allOrdersHadFullCost && hasAnyCost;
    s.estimatedGrossProfit = s.totalPaidSubtotal - s.totalCostOfGoodsSold;

    return s;
}

void Analytics::computeProductSales(const OrderList& orders,
                                    const MenuList& menu,
                                    const InventoryList& inventory,
                                    const DateFilter& filter,
                                    ProductSaleList& outList) {
    outList.clear();

    // 1. Initialize all items from MenuList so 0-sale items are represented
    menu.traverseForward([&](const MenuNode& m) {
        double unitCost = 0.0;
        const bool costKnown = calculateRecipeCost(menu, inventory, m.name, unitCost);
        outList.addOrAggregate(m.name, m.category, 0, 0.0, unitCost, costKnown);
    });

    // 2. Aggregate from paid non-cancelled orders within date range
    orders.traverse([&](const OrderNode& o) {
        if (!filter.matches(o.placedAt)) return;
        if (o.status == OrderStatus::Cancelled) return;
        if (o.paymentStatus != PaymentStatus::Paid) return;

        if (o.items.isEmpty()) {
            const MenuNode* m = menu.search(o.coffee);
            const std::string cat = m ? m->category : "Coffee";
            double unitCost = 0.0;
            const bool costKnown = calculateRecipeCost(menu, inventory, o.coffee, unitCost);
            outList.addOrAggregate(o.coffee, cat, o.quantity, o.subtotal, unitCost, costKnown);
        } else {
            o.items.traverse([&](const OrderItemNode& item) {
                const MenuNode* m = menu.search(item.name);
                const std::string cat = m ? m->category : "Coffee";
                double unitCost = 0.0;
                const bool costKnown = calculateRecipeCost(menu, inventory, item.name, unitCost);
                outList.addOrAggregate(item.name, cat, item.quantity, item.subtotal(), unitCost, costKnown);
            });
        }
    });
}

void Analytics::computeCategorySales(const OrderList& orders,
                                     const MenuList& menu,
                                     const DateFilter& filter,
                                     CategorySaleList& outList) {
    outList.clear();

    ProductSaleList prodList;
    InventoryList dummyInv;
    computeProductSales(orders, menu, dummyInv, filter, prodList);

    prodList.traverse([&](const ProductSaleNode& p) {
        outList.addOrAggregate(p.category, p.quantitySold, p.totalRevenue);
    });

    outList.sortByRevenueDesc();
}

void Analytics::computeIngredientUsage(const OrderList& orders,
                                       const InventoryList& inventory,
                                       const MenuList& menu,
                                       const DateFilter& filter,
                                       IngredientUsageList& outList) {
    outList.clear();

    // 1. Seed all inventory items
    inventory.traverseForward([&](const IngredientNode& ing) {
        outList.addOrAggregate(ing.name, ing.unit, ing.quantity, ing.minStock, 0.0, ing.costPerUnit);
    });

    // 2. Aggregate actual consumption from non-cancelled orders
    orders.traverse([&](const OrderNode& o) {
        if (!filter.matches(o.placedAt)) return;
        if (o.status == OrderStatus::Cancelled) return;

        // If order has recorded deducted items, use the recorded quantities
        bool hadRecordedDeductions = false;
        orders.traverseDeducted(o.orderId, [&](const DeductedItemNode& d) {
            hadRecordedDeductions = true;
            const IngredientNode* ing = inventory.search(d.ingredient);
            const std::string unit = ing ? ing->unit : "";
            const double curStk = ing ? ing->quantity : 0.0;
            const double minStk = ing ? ing->minStock : 0.0;
            const double cpu = ing ? ing->costPerUnit : 0.0;
            outList.addOrAggregate(d.ingredient, unit, curStk, minStk, d.amount, cpu);
        });

        // If no deducted items recorded (e.g. stock deduction was bypassed or older order)
        // estimate from recipes for any non-cancelled order
        if (!hadRecordedDeductions) {
            auto addFromItem = [&](const std::string& itemName, int qty) {
                menu.traverseRecipe(itemName, [&](const RecipeItemNode& r) {
                    const IngredientNode* ing = inventory.search(r.ingredient);
                    const std::string unit = ing ? ing->unit : "";
                    const double curStk = ing ? ing->quantity : 0.0;
                    const double minStk = ing ? ing->minStock : 0.0;
                    const double cpu = ing ? ing->costPerUnit : 0.0;
                    outList.addOrAggregate(r.ingredient, unit, curStk, minStk, r.amountPerUnit * qty, cpu);
                });
            };

            if (o.items.isEmpty()) {
                addFromItem(o.coffee, o.quantity);
            } else {
                o.items.traverse([&](const OrderItemNode& item) {
                    addFromItem(item.name, item.quantity);
                });
            }
        }
    });

    outList.sortByConsumedDesc();
}

void Analytics::computeBaristaPerformance(const OrderList& orders,
                                          const BaristaList& baristas,
                                          const DateFilter& filter,
                                          BaristaPerformanceList& outList) {
    outList.clear();

    const BaristaNode* duty = baristas.duty();
    const std::string dutyName = duty ? duty->name : "";

    // 1. Seed all existing baristas
    baristas.traverse([&](const BaristaNode& b, bool) {
        const bool onDuty = (toLower(b.name) == toLower(dutyName));
        outList.recordOrder(b.name, b.shiftStart, b.shiftEnd, onDuty, false, false, 0.0);
    });

    // 2. Aggregate orders
    orders.traverse([&](const OrderNode& o) {
        if (!filter.matches(o.placedAt)) return;
        if (o.barista.empty()) return;

        const bool isServed = (o.status == OrderStatus::Served);
        const bool isCancelled = (o.status == OrderStatus::Cancelled);
        const double sales = (isServed && o.paymentStatus == PaymentStatus::Paid) ? o.amount : 0.0;

        const BaristaNode* b = baristas.search(o.barista);
        const std::string start = b ? b->shiftStart : "08:00";
        const std::string end   = b ? b->shiftEnd : "22:00";
        const bool onDuty       = (toLower(o.barista) == toLower(dutyName));

        outList.recordOrder(o.barista, start, end, onDuty, isServed, isCancelled, sales);
    });

    outList.sortBySalesDesc();
}

// ---------------------------------------------------------------------------
// CSV Formatters (RFC-4180 standard)
// ---------------------------------------------------------------------------
namespace {

std::string csvEscape(const std::string& field) {
    bool needsQuotes = false;
    for (char c : field) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes) return field;

    std::string out = "\"";
    for (char c : field) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += "\"";
    return out;
}

std::string formatMoney(double val) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.2f", val);
    return std::string(buf);
}

std::string dateFilterHeader(const DateFilter& filter) {
    std::time_t now = std::time(nullptr);
    std::tm* t = std::localtime(&now);
    char timeBuf[64] = "N/A";
    if (t != nullptr) {
        std::strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", t);
    }
    std::string s = "# Cafe Noir Analytics Report\n";
    s += std::string("# Generated: ") + timeBuf + "\n";
    s += "# Filter Range: ";
    if (filter.type == DateRangeType::AllTime) s += "All Time\n\n";
    else if (filter.type == DateRangeType::Today) s += "Today\n\n";
    else if (filter.type == DateRangeType::Last7Days) s += "Last 7 Days\n\n";
    else if (filter.type == DateRangeType::ThisMonth) s += "This Month\n\n";
    else if (filter.type == DateRangeType::ThisYear) s += "This Year\n\n";
    else s += "Custom Range\n\n";
    return s;
}

} // namespace

std::string Analytics::exportSalesSummaryCsv(const SalesSummary& s, const DateFilter& filter) {
    std::string csv = dateFilterHeader(filter);
    csv += "Metric,Value\n";
    csv += "Total Orders," + std::to_string(s.totalOrders) + "\n";
    csv += "Completed (Served) Orders," + std::to_string(s.completedOrders) + "\n";
    csv += "In-Progress Orders," + std::to_string(s.inProgressOrders) + "\n";
    csv += "Cancelled Orders," + std::to_string(s.cancelledOrders) + "\n";
    csv += "Paid Orders Count," + std::to_string(s.paidOrdersCount) + "\n";
    csv += "Unpaid Orders Count," + std::to_string(s.unpaidOrdersCount) + "\n";
    csv += "Total Collected Revenue (Rs)," + formatMoney(s.totalPaidRevenue) + "\n";
    csv += "Subtotal (excl. Tax) (Rs)," + formatMoney(s.totalPaidSubtotal) + "\n";
    csv += "Tax Collected (Rs)," + formatMoney(s.totalPaidTax) + "\n";
    csv += "Uncollected (Unpaid) (Rs)," + formatMoney(s.totalUnpaidAmount) + "\n";
    csv += "Cash Orders Count," + std::to_string(s.cashOrdersCount) + "\n";
    csv += "Cash Paid Revenue (Rs)," + formatMoney(s.cashPaidAmount) + "\n";
    csv += "Card Orders Count," + std::to_string(s.cardOrdersCount) + "\n";
    csv += "Card Paid Revenue (Rs)," + formatMoney(s.cardPaidAmount) + "\n";
    if (s.hasAnyCostData) {
        csv += "Estimated COGS (Rs)," + formatMoney(s.totalCostOfGoodsSold) + "\n";
        csv += "Estimated Gross Profit (Rs)," + formatMoney(s.estimatedGrossProfit) + "\n";
        csv += "Cost Data Completeness," + std::string(s.hasFullCostData ? "Complete" : "Partial") + "\n";
    } else {
        csv += "Estimated COGS,Cost data unavailable\n";
        csv += "Estimated Gross Profit,Cost data unavailable\n";
    }
    return csv;
}

std::string Analytics::exportProductSalesCsv(const ProductSaleList& list, const DateFilter& filter) {
    std::string csv = dateFilterHeader(filter);
    csv += "Item Name,Category,Quantity Sold,Total Revenue (Rs),Unit Recipe Cost (Rs),Total Cost (Rs),Gross Profit (Rs),Profit Status\n";

    list.traverse([&](const ProductSaleNode& p) {
        csv += csvEscape(p.name) + ",";
        csv += csvEscape(p.category) + ",";
        csv += std::to_string(p.quantitySold) + ",";
        csv += formatMoney(p.totalRevenue) + ",";
        if (p.hasCostData) {
            csv += formatMoney(p.unitRecipeCost) + ",";
            csv += formatMoney(p.totalCost) + ",";
            csv += formatMoney(p.grossProfit) + ",";
            csv += "Available\n";
        } else {
            csv += "N/A,N/A,N/A,Cost data unavailable\n";
        }
    });

    return csv;
}

std::string Analytics::exportCategorySalesCsv(const CategorySaleList& list, const DateFilter& filter) {
    std::string csv = dateFilterHeader(filter);
    csv += "Category,Items Sold,Total Revenue (Rs)\n";

    list.traverse([&](const CategorySaleNode& c) {
        csv += csvEscape(c.name) + ",";
        csv += std::to_string(c.itemsSold) + ",";
        csv += formatMoney(c.totalRevenue) + "\n";
    });

    return csv;
}

std::string Analytics::exportRevenueProfitCsv(const SalesSummary& s, const ProductSaleList& list, const DateFilter& filter) {
    std::string csv = dateFilterHeader(filter);
    csv += "=== REVENUE AND PROFIT OVERVIEW ===\n";
    csv += "Total Collected Revenue (Rs)," + formatMoney(s.totalPaidRevenue) + "\n";
    csv += "Total Tax Collected (Rs)," + formatMoney(s.totalPaidTax) + "\n";
    csv += "Net Revenue (excl. Tax) (Rs)," + formatMoney(s.totalPaidSubtotal) + "\n";
    csv += "Cash Paid Revenue (Rs)," + formatMoney(s.cashPaidAmount) + " (" + std::to_string(s.cashOrdersCount) + " orders)\n";
    csv += "Card Paid Revenue (Rs)," + formatMoney(s.cardPaidAmount) + " (" + std::to_string(s.cardOrdersCount) + " orders)\n";
    if (s.hasAnyCostData) {
        csv += "Estimated Cost of Goods Sold (Rs)," + formatMoney(s.totalCostOfGoodsSold) + "\n";
        csv += "Estimated Gross Profit (Rs)," + formatMoney(s.estimatedGrossProfit) + "\n";
        csv += "Cost Data Status," + std::string(s.hasFullCostData ? "Complete" : "Partial / Incomplete") + "\n\n";
    } else {
        csv += "Estimated Cost of Goods Sold,Cost data unavailable\n";
        csv += "Estimated Gross Profit,Cost data unavailable\n";
        csv += "Cost Data Status,No ingredient cost data recorded\n\n";
    }

    csv += "=== ITEM-WISE BREAKDOWN ===\n";
    csv += "Item Name,Category,Quantity Sold,Revenue (Rs),Unit Cost (Rs),Total Cost (Rs),Gross Profit (Rs)\n";
    list.traverse([&](const ProductSaleNode& p) {
        csv += csvEscape(p.name) + ",";
        csv += csvEscape(p.category) + ",";
        csv += std::to_string(p.quantitySold) + ",";
        csv += formatMoney(p.totalRevenue) + ",";
        if (p.hasCostData) {
            csv += formatMoney(p.unitRecipeCost) + ",";
            csv += formatMoney(p.totalCost) + ",";
            csv += formatMoney(p.grossProfit) + "\n";
        } else {
            csv += "N/A,N/A,N/A\n";
        }
    });

    return csv;
}

std::string Analytics::exportInventoryUsageCsv(const IngredientUsageList& list, const DateFilter& filter) {
    std::string csv = dateFilterHeader(filter);
    csv += "Ingredient,Unit,Current Stock,Min Stock Level,Stock Status,Consumed In Period,Unit Cost (Rs),Total Consumption Cost (Rs)\n";

    list.traverse([&](const IngredientUsageNode& u) {
        std::string status = "Normal";
        if (u.currentStock <= 0.0) status = "Out of Stock";
        else if (u.currentStock <= u.minStock) status = "Low Stock";

        csv += csvEscape(u.name) + ",";
        csv += csvEscape(u.unit) + ",";
        csv += formatMoney(u.currentStock) + ",";
        csv += formatMoney(u.minStock) + ",";
        csv += status + ",";
        csv += formatMoney(u.totalConsumed) + ",";
        if (u.costPerUnit > 0.0) {
            csv += formatMoney(u.costPerUnit) + ",";
            csv += formatMoney(u.totalUsageCost) + "\n";
        } else {
            csv += "N/A,N/A\n";
        }
    });

    return csv;
}

std::string Analytics::exportRestockLogCsv(const RestockLogList& list, const DateFilter& filter) {
    std::string csv = dateFilterHeader(filter);
    csv += "Ingredient,Amount Added,Date & Time\n";

    list.traverse([&](const RestockNode& r) {
        if (r.timestamp > 0 && !filter.matches(r.timestamp)) return;
        csv += csvEscape(r.ingredient) + ",";
        csv += formatMoney(r.amountAdded) + ",";
        if (r.timestamp > 0) {
            std::tm* t = std::localtime(&r.timestamp);
            char buf[64];
            std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", t);
            csv += csvEscape(buf) + "\n";
        } else {
            csv += "N/A\n";
        }
    });

    return csv;
}

std::string Analytics::exportBaristaPerformanceCsv(const BaristaPerformanceList& list, const DateFilter& filter) {
    std::string csv = dateFilterHeader(filter);
    csv += "Barista Name,Shift Start,Shift End,Duty Status,Total Orders,Served Orders,Cancelled Orders,Total Sales (Rs)\n";

    list.traverse([&](const BaristaPerformanceNode& b) {
        csv += csvEscape(b.name) + ",";
        csv += csvEscape(b.shiftStart) + ",";
        csv += csvEscape(b.shiftEnd) + ",";
        csv += std::string(b.isOnDuty ? "On Duty" : "Off Duty") + ",";
        csv += std::to_string(b.totalOrders) + ",";
        csv += std::to_string(b.servedOrders) + ",";
        csv += std::to_string(b.cancelledOrders) + ",";
        csv += formatMoney(b.totalSales) + "\n";
    });

    return csv;
}

} // namespace cn
