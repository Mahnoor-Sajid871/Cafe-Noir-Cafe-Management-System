#pragma once
// ---------------------------------------------------------------------------
// InventoryList : DOUBLY linked list of raw ingredients.
// Positions are 1-based. Names are unique (case-insensitive). Pure C++17.
// ---------------------------------------------------------------------------
#include <functional>
#include <string>
#include "DSError.h"

namespace cn {

struct IngredientNode {
    std::string     name;
    double          quantity;
    std::string     unit;       // "g", "ml", "pieces"
    double          minStock;   // low-stock threshold
    double          costPerUnit;// cost per g/ml/piece (0.0 if unavailable)
    IngredientNode* next;
    IngredientNode* prev;

    IngredientNode(std::string n, double qty, std::string u, double minStk, double cpu = 0.0);
};

struct IngredientRecord {
    std::string name;
    double      quantity;
    std::string unit;
    double      minStock;
    double      costPerUnit;
};

// Singly linked list node recording restocking history
struct RestockNode {
    std::string  ingredient;
    double       amountAdded;
    long long    timestamp;
    RestockNode* next;

    RestockNode(std::string ing, double amt, long long ts);
};

class RestockLogList {
public:
    RestockLogList();
    ~RestockLogList();
    RestockLogList(const RestockLogList&) = delete;
    RestockLogList& operator=(const RestockLogList&) = delete;

    void addLog(const std::string& ingredient, double amountAdded, long long timestamp = 0);
    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(RestockLogList& other) noexcept;
    void traverse(const std::function<void(const RestockNode&)>& visit) const;

private:
    RestockNode* head_;
    RestockNode* tail_;
    int          size_;
};

class InventoryList {
public:
    InventoryList();
    ~InventoryList();
    InventoryList(const InventoryList&) = delete;
    InventoryList& operator=(const InventoryList&) = delete;

    static std::string normalizeUnit(const std::string& unit);   // throws DSError if invalid
    static void validate(const std::string& name, double quantity,
                         const std::string& unit, double minStock, double costPerUnit = 0.0);
    void checkPosition(int pos) const;                           // valid: 1 .. count()+1

    void insertFront(const std::string& name, double quantity, const std::string& unit,
                     double minStock, double costPerUnit = 0.0);
    void insertEnd  (const std::string& name, double quantity, const std::string& unit,
                     double minStock, double costPerUnit = 0.0);
    void insertAt   (int pos, const std::string& name, double quantity, const std::string& unit,
                     double minStock, double costPerUnit = 0.0);

    IngredientRecord deleteFront();
    IngredientRecord deleteEnd();
    IngredientRecord deleteAt(int pos);
    IngredientRecord deleteByName(const std::string& name);

    const IngredientNode* search(const std::string& name) const;
    int  positionOf(const std::string& name) const;
    void update(const std::string& oldName, const std::string& newName,
                double newQuantity, const std::string& newUnit, double newMinStock,
                double newCostPerUnit = 0.0);
    void setCostPerUnit(const std::string& name, double cost);

    void addStock    (const std::string& name, double delta, long long timestamp = 0); // delta > 0, records log
    void deductStock (const std::string& name, double delta);    // throws DSError if insufficient
    void restoreStock(const std::string& name, double delta);    // no-op if ingredient no longer exists

    int  lowStockCount() const;    // quantity > 0 && quantity <= minStock
    int  outOfStockCount() const;  // quantity <= 0
    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(InventoryList& other) noexcept;

    const RestockLogList& restockLogs() const { return restockLogs_; }
    RestockLogList&       restockLogs()       { return restockLogs_; }

    void traverseForward (const std::function<void(const IngredientNode&)>& visit) const;
    void traverseBackward(const std::function<void(const IngredientNode&)>& visit) const;

private:
    IngredientNode* head_;
    IngredientNode* tail_;
    int             size_;
    RestockLogList  restockLogs_;

    IngredientNode*  findNode(const std::string& name) const;
    IngredientNode*  makeNode(const std::string& name, double quantity,
                              const std::string& unit, double minStock, double costPerUnit) const;
    IngredientRecord unlink(IngredientNode* node);
};

} // namespace cn
