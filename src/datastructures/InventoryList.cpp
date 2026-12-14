#include "InventoryList.h"
#include "StringUtil.h"
#include <chrono>
#include <cmath>
#include <ctime>
#include <utility>

namespace cn {

namespace {
const std::size_t kMaxIngredientName = 60;
const double kEps = 1e-9;
} // namespace

IngredientNode::IngredientNode(std::string n, double qty, std::string u, double minStk, double cpu)
    : name(std::move(n)), quantity(qty), unit(std::move(u)), minStock(minStk),
      costPerUnit(cpu < 0.0 ? 0.0 : cpu),
      next(nullptr), prev(nullptr) {}

RestockNode::RestockNode(std::string ing, double amt, long long ts)
    : ingredient(std::move(ing)), amountAdded(amt), timestamp(ts), next(nullptr) {}

RestockLogList::RestockLogList() : head_(nullptr), tail_(nullptr), size_(0) {}

RestockLogList::~RestockLogList() { clear(); }

void RestockLogList::clear() {
    while (head_ != nullptr) {
        RestockNode* doomed = head_;
        head_ = head_->next;
        delete doomed;
    }
    tail_ = nullptr;
    size_ = 0;
}

void RestockLogList::swap(RestockLogList& other) noexcept {
    std::swap(head_, other.head_);
    std::swap(tail_, other.tail_);
    std::swap(size_, other.size_);
}

void RestockLogList::addLog(const std::string& ingredient, double amountAdded, long long timestamp) {
    if (ingredient.empty() || amountAdded <= 0.0) return;
    if (timestamp <= 0) {
        timestamp = static_cast<long long>(std::time(nullptr));
    }
    auto* n = new RestockNode(ingredient, amountAdded, timestamp);
    if (tail_ == nullptr) {
        head_ = tail_ = n;
    } else {
        tail_->next = n;
        tail_ = n;
    }
    ++size_;
}

void RestockLogList::traverse(const std::function<void(const RestockNode&)>& visit) const {
    for (RestockNode* cur = head_; cur != nullptr; cur = cur->next) {
        visit(*cur);
    }
}

InventoryList::InventoryList() : head_(nullptr), tail_(nullptr), size_(0) {}

InventoryList::~InventoryList() { clear(); }

void InventoryList::clear() {
    while (head_ != nullptr) {
        IngredientNode* doomed = head_;
        head_ = head_->next;
        delete doomed;
    }
    tail_ = nullptr;
    size_ = 0;
    restockLogs_.clear();
}

void InventoryList::swap(InventoryList& other) noexcept {
    std::swap(head_, other.head_);
    std::swap(tail_, other.tail_);
    std::swap(size_, other.size_);
    restockLogs_.swap(other.restockLogs_);
}

std::string InventoryList::normalizeUnit(const std::string& unit) {
    const std::string u = util::trim(unit);
    if (util::equalsIgnoreCase(u, "g"))      return "g";
    if (util::equalsIgnoreCase(u, "ml"))     return "ml";
    if (util::equalsIgnoreCase(u, "pieces")) return "pieces";
    throw DSError("Unit must be 'g', 'ml', or 'pieces'.");
}

void InventoryList::validate(const std::string& name, double quantity,
                             const std::string& unit, double minStock, double costPerUnit) {
    const std::string trimmed = util::trim(name);
    if (trimmed.empty())
        throw DSError("Ingredient name cannot be empty.");
    if (trimmed.size() > kMaxIngredientName)
        throw DSError("Ingredient name must be at most 60 characters.");
    if (!std::isfinite(quantity) || quantity < 0.0)
        throw DSError("Quantity must be zero or a positive number.");
    if (quantity > 100000000.0)
        throw DSError("Quantity is unrealistically large.");
    normalizeUnit(unit);
    if (!std::isfinite(minStock) || minStock < 0.0)
        throw DSError("Minimum stock level must be zero or a positive number.");
    if (minStock > 100000000.0)
        throw DSError("Minimum stock level is unrealistically large.");
    if (!std::isfinite(costPerUnit) || costPerUnit < 0.0)
        throw DSError("Cost per unit must be zero or a positive number.");
}

void InventoryList::checkPosition(int pos) const {
    if (pos < 1 || pos > size_ + 1)
        throw DSError("Position must be between 1 and " + std::to_string(size_ + 1) + ".");
}

IngredientNode* InventoryList::makeNode(const std::string& name, double quantity,
                                        const std::string& unit, double minStock, double costPerUnit) const {
    validate(name, quantity, unit, minStock, costPerUnit);
    if (findNode(name) != nullptr)
        throw DSError("Ingredient '" + util::trim(name) + "' already exists.");
    const double cleanQty = (quantity <= kEps) ? 0.0 : quantity;
    const double cleanCost = (costPerUnit <= kEps) ? 0.0 : costPerUnit;
    return new IngredientNode(util::trim(name), cleanQty, normalizeUnit(unit), minStock, cleanCost);
}

void InventoryList::insertFront(const std::string& name, double quantity,
                                const std::string& unit, double minStock, double costPerUnit) {
    IngredientNode* node = makeNode(name, quantity, unit, minStock, costPerUnit);
    if (head_ == nullptr) {
        head_ = tail_ = node;
    } else {
        node->next = head_;
        head_->prev = node;
        head_ = node;
    }
    ++size_;
}

void InventoryList::insertEnd(const std::string& name, double quantity,
                              const std::string& unit, double minStock, double costPerUnit) {
    IngredientNode* node = makeNode(name, quantity, unit, minStock, costPerUnit);
    if (tail_ == nullptr) {
        head_ = tail_ = node;
    } else {
        node->prev = tail_;
        tail_->next = node;
        tail_ = node;
    }
    ++size_;
}

void InventoryList::insertAt(int pos, const std::string& name, double quantity,
                             const std::string& unit, double minStock, double costPerUnit) {
    checkPosition(pos);
    if (pos == 1)         { insertFront(name, quantity, unit, minStock, costPerUnit); return; }
    if (pos == size_ + 1) { insertEnd(name, quantity, unit, minStock, costPerUnit);   return; }
    IngredientNode* node = makeNode(name, quantity, unit, minStock, costPerUnit);
    IngredientNode* cur = head_;
    for (int i = 1; i < pos; ++i) cur = cur->next;
    node->prev = cur->prev;
    node->next = cur;
    cur->prev->next = node;
    cur->prev = node;
    ++size_;
}

IngredientRecord InventoryList::unlink(IngredientNode* node) {
    if (node->prev != nullptr) node->prev->next = node->next; else head_ = node->next;
    if (node->next != nullptr) node->next->prev = node->prev; else tail_ = node->prev;
    IngredientRecord rec{node->name, node->quantity, node->unit, node->minStock, node->costPerUnit};
    delete node;
    --size_;
    return rec;
}

IngredientRecord InventoryList::deleteFront() {
    if (head_ == nullptr) throw DSError("Inventory is empty.");
    return unlink(head_);
}

IngredientRecord InventoryList::deleteEnd() {
    if (tail_ == nullptr) throw DSError("Inventory is empty.");
    return unlink(tail_);
}

IngredientRecord InventoryList::deleteByName(const std::string& name) {
    if (head_ == nullptr) throw DSError("Inventory is empty.");
    IngredientNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("Ingredient '" + util::trim(name) + "' was not found.");
    return unlink(node);
}

IngredientRecord InventoryList::deleteAt(int pos) {
    if (head_ == nullptr) throw DSError("Inventory is empty.");
    if (pos < 1 || pos > size_)
        throw DSError("Position must be between 1 and " + std::to_string(size_) + ".");
    if (pos == 1)     return deleteFront();
    if (pos == size_) return deleteEnd();
    IngredientNode* cur = head_;
    for (int i = 1; i < pos; ++i) cur = cur->next;
    return unlink(cur);
}

IngredientNode* InventoryList::findNode(const std::string& name) const {
    const std::string key = util::trim(name);
    for (IngredientNode* cur = head_; cur != nullptr; cur = cur->next)
        if (util::equalsIgnoreCase(cur->name, key)) return cur;
    return nullptr;
}

const IngredientNode* InventoryList::search(const std::string& name) const {
    return findNode(name);
}

int InventoryList::positionOf(const std::string& name) const {
    const std::string key = util::trim(name);
    int pos = 1;
    for (IngredientNode* cur = head_; cur != nullptr; cur = cur->next, ++pos)
        if (util::equalsIgnoreCase(cur->name, key)) return pos;
    return 0;
}

void InventoryList::update(const std::string& oldName, const std::string& newName,
                           double newQuantity, const std::string& newUnit, double newMinStock,
                           double newCostPerUnit) {
    if (head_ == nullptr) throw DSError("Inventory is empty.");
    IngredientNode* node = findNode(oldName);
    if (node == nullptr)
        throw DSError("Ingredient '" + util::trim(oldName) + "' was not found.");
    validate(newName, newQuantity, newUnit, newMinStock, newCostPerUnit);
    IngredientNode* other = findNode(newName);
    if (other != nullptr && other != node)
        throw DSError("Ingredient '" + util::trim(newName) + "' already exists.");
    node->name        = util::trim(newName);
    node->quantity    = (newQuantity <= kEps) ? 0.0 : newQuantity;
    node->unit        = normalizeUnit(newUnit);
    node->minStock    = newMinStock;
    node->costPerUnit = (newCostPerUnit <= kEps) ? 0.0 : newCostPerUnit;
}

void InventoryList::setCostPerUnit(const std::string& name, double cost) {
    IngredientNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("Ingredient '" + util::trim(name) + "' was not found.");
    if (!std::isfinite(cost) || cost < 0.0)
        throw DSError("Cost per unit must be non-negative.");
    node->costPerUnit = (cost <= kEps) ? 0.0 : cost;
}

void InventoryList::addStock(const std::string& name, double delta, long long timestamp) {
    if (head_ == nullptr) throw DSError("Inventory is empty.");
    if (!std::isfinite(delta) || delta <= 0.0)
        throw DSError("Added stock quantity must be greater than zero.");
    IngredientNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("Ingredient '" + util::trim(name) + "' was not found.");
    if (node->quantity + delta > 100000000.0)
        throw DSError("Resulting stock quantity is unrealistically large.");
    node->quantity += delta;
    restockLogs_.addLog(node->name, delta, timestamp);
}

void InventoryList::deductStock(const std::string& name, double delta) {
    if (!std::isfinite(delta) || delta < 0.0)
        throw DSError("Deduction quantity cannot be negative.");
    if (delta <= kEps) return;
    IngredientNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("Ingredient '" + util::trim(name) + "' is missing from inventory.");
    if (node->quantity + kEps < delta) {
        throw DSError("Insufficient stock for '" + node->name + "'.");
    }
    node->quantity -= delta;
    if (node->quantity <= kEps) node->quantity = 0.0;
}

void InventoryList::restoreStock(const std::string& name, double delta) {
    if (!std::isfinite(delta) || delta <= kEps) return;
    IngredientNode* node = findNode(name);
    if (node != nullptr) {
        node->quantity += delta;
    }
}

int InventoryList::lowStockCount() const {
    int c = 0;
    for (IngredientNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (cur->quantity > kEps && cur->quantity <= cur->minStock + kEps) ++c;
    }
    return c;
}

int InventoryList::outOfStockCount() const {
    int c = 0;
    for (IngredientNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (cur->quantity <= kEps) ++c;
    }
    return c;
}

void InventoryList::traverseForward(const std::function<void(const IngredientNode&)>& visit) const {
    for (IngredientNode* cur = head_; cur != nullptr; cur = cur->next) visit(*cur);
}

void InventoryList::traverseBackward(const std::function<void(const IngredientNode&)>& visit) const {
    for (IngredientNode* cur = tail_; cur != nullptr; cur = cur->prev) visit(*cur);
}

} // namespace cn
