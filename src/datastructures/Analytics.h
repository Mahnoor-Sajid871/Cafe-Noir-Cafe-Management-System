#pragma once
// ---------------------------------------------------------------------------
// Analytics : Pure C++17 analytics algorithms and reports calculation engine.
// All rankings, breakdowns, aggregations, and metrics are computed into
// manually linked list structures without STL containers or Qt dependencies.
// ---------------------------------------------------------------------------
#include <ctime>
#include <functional>
#include <string>
#include "BaristaList.h"
#include "CategoryList.h"
#include "InventoryList.h"
#include "MenuList.h"
#include "OrderList.h"

namespace cn {

enum class DateRangeType {
    AllTime,
    Today,
    Last7Days,
    ThisMonth,
    ThisYear,
    Custom
};

struct DateFilter {
    DateRangeType type{DateRangeType::AllTime};
    std::time_t   startTimestamp{0};
    std::time_t   endTimestamp{0}; // 0 = no upper bound

    bool matches(std::time_t ts) const {
        if (type == DateRangeType::AllTime) return true;
        if (ts <= 0) return false;
        if (startTimestamp > 0 && ts < startTimestamp) return false;
        if (endTimestamp > 0 && ts > endTimestamp) return false;
        return true;
    }

    static DateFilter makeAllTime();
    static DateFilter makeToday(std::time_t now = 0);
    static DateFilter makeLast7Days(std::time_t now = 0);
    static DateFilter makeThisMonth(std::time_t now = 0);
    static DateFilter makeThisYear(std::time_t now = 0);
    static DateFilter makeCustom(std::time_t start, std::time_t end);
};

// ---------------------------------------------------------------------------
// Sales summary KPI metrics
// ---------------------------------------------------------------------------
struct SalesSummary {
    int    totalOrders{0};
    int    completedOrders{0};  // OrderStatus::Served
    int    cancelledOrders{0};  // OrderStatus::Cancelled
    int    inProgressOrders{0}; // Pending, Preparing, Ready

    int    paidOrdersCount{0};
    int    unpaidOrdersCount{0};

    double totalPaidRevenue{0.0};  // collected grand total (subtotal + tax) of paid orders
    double totalPaidSubtotal{0.0}; // subtotal (excl. tax) of paid orders
    double totalPaidTax{0.0};      // tax collected from paid orders
    double totalUnpaidAmount{0.0}; // grand total of unpaid non-cancelled orders

    int    cashOrdersCount{0};
    double cashPaidAmount{0.0};

    int    cardOrdersCount{0};
    double cardPaidAmount{0.0};

    // Cost & Profit metrics (only calculated if cost data exists)
    double totalCostOfGoodsSold{0.0};
    bool   hasFullCostData{false};
    bool   hasPartialCostData{false};
    bool   hasAnyCostData{false};
    double estimatedGrossProfit{0.0}; // totalPaidSubtotal - totalCostOfGoodsSold
};

// ---------------------------------------------------------------------------
// Product Sales Linked List (manual singly linked list)
// ---------------------------------------------------------------------------
struct ProductSaleNode {
    std::string      name;
    std::string      category;
    int              quantitySold{0};
    double           totalRevenue{0.0};
    double           unitRecipeCost{0.0};
    bool             hasCostData{false};
    double           totalCost{0.0};
    double           grossProfit{0.0};
    ProductSaleNode* next{nullptr};

    ProductSaleNode(std::string n, std::string cat);
};

class ProductSaleList {
public:
    ProductSaleList();
    ~ProductSaleList();
    ProductSaleList(const ProductSaleList&) = delete;
    ProductSaleList& operator=(const ProductSaleList&) = delete;

    void addOrAggregate(const std::string& name, const std::string& category,
                        int quantity, double revenue, double unitCost, bool costKnown);
    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(ProductSaleList& other) noexcept;

    void sortByQuantityDesc();
    void sortByRevenueDesc();

    void traverse(const std::function<void(const ProductSaleNode&)>& visit) const;

private:
    ProductSaleNode* head_;
    int              size_;

    ProductSaleNode* findNode(const std::string& name) const;
    static ProductSaleNode* sortList(ProductSaleNode* head,
                                     const std::function<bool(const ProductSaleNode*, const ProductSaleNode*)>& lessThan);
};

// ---------------------------------------------------------------------------
// Category Sales Linked List (manual singly linked list)
// ---------------------------------------------------------------------------
struct CategorySaleNode {
    std::string       name;
    int               itemsSold{0};
    double            totalRevenue{0.0};
    CategorySaleNode* next{nullptr};

    CategorySaleNode(std::string n);
};

class CategorySaleList {
public:
    CategorySaleList();
    ~CategorySaleList();
    CategorySaleList(const CategorySaleList&) = delete;
    CategorySaleList& operator=(const CategorySaleList&) = delete;

    void addOrAggregate(const std::string& name, int quantity, double revenue);
    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(CategorySaleList& other) noexcept;

    void sortByRevenueDesc();
    void traverse(const std::function<void(const CategorySaleNode&)>& visit) const;

private:
    CategorySaleNode* head_;
    int               size_;

    CategorySaleNode* findNode(const std::string& name) const;
};

// ---------------------------------------------------------------------------
// Ingredient Usage Linked List (manual singly linked list)
// ---------------------------------------------------------------------------
struct IngredientUsageNode {
    std::string          name;
    std::string          unit;
    double               currentStock{0.0};
    double               minStock{0.0};
    double               totalConsumed{0.0};
    double               costPerUnit{0.0};
    double               totalUsageCost{0.0};
    IngredientUsageNode* next{nullptr};

    IngredientUsageNode(std::string n, std::string u, double curStk, double minStk, double cpu);
};

class IngredientUsageList {
public:
    IngredientUsageList();
    ~IngredientUsageList();
    IngredientUsageList(const IngredientUsageList&) = delete;
    IngredientUsageList& operator=(const IngredientUsageList&) = delete;

    void addOrAggregate(const std::string& name, const std::string& unit,
                        double currentStock, double minStock, double consumed, double costPerUnit);
    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(IngredientUsageList& other) noexcept;

    void sortByConsumedDesc();
    void traverse(const std::function<void(const IngredientUsageNode&)>& visit) const;

private:
    IngredientUsageNode* head_;
    int                  size_;

    IngredientUsageNode* findNode(const std::string& name) const;
};

// ---------------------------------------------------------------------------
// Barista Performance Linked List (manual singly linked list)
// ---------------------------------------------------------------------------
struct BaristaPerformanceNode {
    std::string             name;
    std::string             shiftStart;
    std::string             shiftEnd;
    bool                    isOnDuty{false};
    int                     totalOrders{0};
    int                     servedOrders{0};
    int                     cancelledOrders{0};
    double                  totalSales{0.0}; // sales from served/paid orders
    BaristaPerformanceNode* next{nullptr};

    BaristaPerformanceNode(std::string n, std::string start, std::string end, bool onDuty);
};

class BaristaPerformanceList {
public:
    BaristaPerformanceList();
    ~BaristaPerformanceList();
    BaristaPerformanceList(const BaristaPerformanceList&) = delete;
    BaristaPerformanceList& operator=(const BaristaPerformanceList&) = delete;

    void recordOrder(const std::string& name, const std::string& start, const std::string& end,
                     bool onDuty, bool isServed, bool isCancelled, double sales);
    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(BaristaPerformanceList& other) noexcept;

    void sortBySalesDesc();
    void traverse(const std::function<void(const BaristaPerformanceNode&)>& visit) const;

private:
    BaristaPerformanceNode* head_;
    int                     size_;

    BaristaPerformanceNode* findNode(const std::string& name) const;
};

// ---------------------------------------------------------------------------
// Analytics Engine
// ---------------------------------------------------------------------------
class Analytics {
public:
    static SalesSummary computeSalesSummary(const OrderList& orders,
                                            const MenuList& menu,
                                            const InventoryList& inventory,
                                            const DateFilter& filter);

    static void computeProductSales(const OrderList& orders,
                                    const MenuList& menu,
                                    const InventoryList& inventory,
                                    const DateFilter& filter,
                                    ProductSaleList& outList);

    static void computeCategorySales(const OrderList& orders,
                                     const MenuList& menu,
                                     const DateFilter& filter,
                                     CategorySaleList& outList);

    static void computeIngredientUsage(const OrderList& orders,
                                       const InventoryList& inventory,
                                       const MenuList& menu,
                                       const DateFilter& filter,
                                       IngredientUsageList& outList);

    static void computeBaristaPerformance(const OrderList& orders,
                                          const BaristaList& baristas,
                                          const DateFilter& filter,
                                          BaristaPerformanceList& outList);

    // Calculates recipe cost for a single item. Returns true if fully available,
    // false if partial or zero cost data.
    static bool calculateRecipeCost(const MenuList& menu,
                                    const InventoryList& inventory,
                                    const std::string& menuItemName,
                                    double& outCost);

    // CSV formatters
    static std::string exportSalesSummaryCsv(const SalesSummary& s, const DateFilter& filter);
    static std::string exportProductSalesCsv(const ProductSaleList& list, const DateFilter& filter);
    static std::string exportCategorySalesCsv(const CategorySaleList& list, const DateFilter& filter);
    static std::string exportRevenueProfitCsv(const SalesSummary& s, const ProductSaleList& list, const DateFilter& filter);
    static std::string exportInventoryUsageCsv(const IngredientUsageList& list, const DateFilter& filter);
    static std::string exportRestockLogCsv(const RestockLogList& list, const DateFilter& filter);
    static std::string exportBaristaPerformanceCsv(const BaristaPerformanceList& list, const DateFilter& filter);
};

} // namespace cn
