#include "OrderList.h"
#include "StringUtil.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace cn {

static const std::size_t kMaxText = 60;
static const double kMoneyEps = 1e-6;

// ------------------------------------------------------------------ enums
const char* statusToString(OrderStatus s) {
    switch (s) {
        case OrderStatus::Pending:   return "Pending";
        case OrderStatus::Preparing: return "Preparing";
        case OrderStatus::Ready:     return "Ready";
        case OrderStatus::Served:    return "Served";
        case OrderStatus::Cancelled: return "Cancelled";
    }
    return "Pending";
}

OrderStatus statusFromString(const std::string& text) {
    const std::string t = util::trim(text);
    if (util::equalsIgnoreCase(t, "Pending"))   return OrderStatus::Pending;
    if (util::equalsIgnoreCase(t, "Preparing")) return OrderStatus::Preparing;
    if (util::equalsIgnoreCase(t, "Ready"))     return OrderStatus::Ready;
    if (util::equalsIgnoreCase(t, "Served"))    return OrderStatus::Served;
    if (util::equalsIgnoreCase(t, "Cancelled")) return OrderStatus::Cancelled;
    throw DSError("Unknown status '" + t + "'. Use Pending, Preparing, Ready, Served or Cancelled.");
}

const char* paymentMethodToString(PaymentMethod m) {
    return (m == PaymentMethod::Card) ? "Card" : "Cash";
}

PaymentMethod paymentMethodFromString(const std::string& text) {
    const std::string t = util::trim(text);
    if (util::equalsIgnoreCase(t, "Cash")) return PaymentMethod::Cash;
    if (util::equalsIgnoreCase(t, "Card")) return PaymentMethod::Card;
    throw DSError("Unknown payment method '" + t + "'. Use Cash or Card.");
}

const char* paymentStatusToString(PaymentStatus s) {
    return (s == PaymentStatus::Paid) ? "Paid" : "Unpaid";
}

PaymentStatus paymentStatusFromString(const std::string& text) {
    const std::string t = util::trim(text);
    if (util::equalsIgnoreCase(t, "Paid"))   return PaymentStatus::Paid;
    if (util::equalsIgnoreCase(t, "Unpaid")) return PaymentStatus::Unpaid;
    throw DSError("Unknown payment status '" + t + "'. Use Paid or Unpaid.");
}

// ----------------------------------------------------------- OrderItemList
OrderItemNode::OrderItemNode(std::string n, int qty, double price)
    : name(std::move(n)), quantity(qty), unitPrice(price), next(nullptr) {}

OrderItemList::OrderItemList() : head_(nullptr), tail_(nullptr), size_(0) {}

OrderItemList::~OrderItemList() { clear(); }

void OrderItemList::clear() {
    while (head_ != nullptr) {
        OrderItemNode* doomed = head_;
        head_ = head_->next;
        delete doomed;
    }
    tail_ = nullptr;
    size_ = 0;
}

void OrderItemList::swap(OrderItemList& other) noexcept {
    std::swap(head_, other.head_);
    std::swap(tail_, other.tail_);
    std::swap(size_, other.size_);
}

void OrderItemList::copyFrom(const OrderItemList& src) {
    if (this == &src) return;
    OrderItemList tmp;
    src.traverse([&](const OrderItemNode& n) {
        tmp.addItem(n.name, n.quantity, n.unitPrice);
    });
    swap(tmp);
}

OrderItemNode* OrderItemList::findNode(const std::string& name) const {
    const std::string key = util::trim(name);
    for (OrderItemNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (util::equalsIgnoreCase(cur->name, key)) return cur;
    }
    return nullptr;
}

const OrderItemNode* OrderItemList::search(const std::string& name) const {
    return findNode(name);
}

void OrderItemList::addItem(const std::string& name, int quantity, double unitPrice) {
    const std::string clean = util::trim(name);
    if (clean.empty())
        throw DSError("Item name cannot be empty.");
    if (clean.size() > kMaxText)
        throw DSError("Item name must be at most 60 characters.");
    if (quantity < 1 || quantity > 10000)
        throw DSError("Item quantity must be between 1 and 10000.");
    if (!std::isfinite(unitPrice) || unitPrice < 0.0)
        throw DSError("Unit price must be zero or a positive number.");

    OrderItemNode* existing = findNode(clean);
    if (existing != nullptr) {
        if (existing->quantity + quantity > 10000)
            throw DSError("Total quantity for '" + existing->name + "' is too large.");
        existing->quantity += quantity;
        existing->unitPrice = unitPrice;
        return;
    }

    auto* node = new OrderItemNode(clean, quantity, unitPrice);
    if (tail_ == nullptr) {
        head_ = tail_ = node;
    } else {
        tail_->next = node;
        tail_ = node;
    }
    ++size_;
}

void OrderItemList::setQuantity(const std::string& name, int quantity) {
    if (quantity <= 0) {
        removeItem(name);
        return;
    }
    if (quantity > 10000)
        throw DSError("Item quantity must be at most 10000.");
    OrderItemNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("'" + util::trim(name) + "' is not in the cart.");
    node->quantity = quantity;
}

void OrderItemList::increment(const std::string& name) {
    OrderItemNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("'" + util::trim(name) + "' is not in the cart.");
    if (node->quantity >= 10000)
        throw DSError("Item quantity cannot exceed 10000.");
    ++node->quantity;
}

void OrderItemList::decrement(const std::string& name) {
    OrderItemNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("'" + util::trim(name) + "' is not in the cart.");
    if (node->quantity <= 1) removeItem(name);
    else                     --node->quantity;
}

void OrderItemList::removeItem(const std::string& name) {
    const std::string key = util::trim(name);
    if (head_ == nullptr) throw DSError("The cart is empty.");
    if (util::equalsIgnoreCase(head_->name, key)) {
        OrderItemNode* doomed = head_;
        head_ = doomed->next;
        if (head_ == nullptr) tail_ = nullptr;
        delete doomed;
        --size_;
        return;
    }
    OrderItemNode* prev = head_;
    while (prev->next != nullptr && !util::equalsIgnoreCase(prev->next->name, key))
        prev = prev->next;
    if (prev->next == nullptr)
        throw DSError("'" + key + "' is not in the cart.");
    OrderItemNode* doomed = prev->next;
    prev->next = doomed->next;
    if (doomed == tail_) tail_ = prev;
    delete doomed;
    --size_;
}

int OrderItemList::renameItem(const std::string& oldName, const std::string& newName) {
    const std::string fresh = util::trim(newName);
    if (fresh.empty()) return 0;
    int changed = 0;
    for (OrderItemNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (util::equalsIgnoreCase(cur->name, oldName)) {
            cur->name = fresh;
            ++changed;
        }
    }
    return changed;
}

int OrderItemList::totalQuantity() const {
    int total = 0;
    for (OrderItemNode* cur = head_; cur != nullptr; cur = cur->next) total += cur->quantity;
    return total;
}

double OrderItemList::subtotal() const {
    double sum = 0.0;
    for (OrderItemNode* cur = head_; cur != nullptr; cur = cur->next) sum += cur->subtotal();
    return OrderList::roundMoney(sum);
}

std::string OrderItemList::summaryLabel() const {
    if (head_ == nullptr) return "";
    if (size_ == 1) return head_->name;
    return head_->name + " (+" + std::to_string(size_ - 1) + " more)";
}

void OrderItemList::traverse(const std::function<void(const OrderItemNode&)>& visit) const {
    for (OrderItemNode* cur = head_; cur != nullptr; cur = cur->next) visit(*cur);
}

// -------------------------------------------------------------------- node
DeductedItemNode::DeductedItemNode(std::string ing, double amt)
    : ingredient(std::move(ing)), amount(amt), next(nullptr) {}

OrderNode::OrderNode(int id, std::string cust, std::string cof, std::string bar, OrderStatus st,
                     double amt, std::time_t when, int qty, bool deducted)
    : orderId(id), customer(std::move(cust)), coffee(std::move(cof)),
      barista(std::move(bar)), status(st), amount(amt), placedAt(when),
      quantity(qty), stockDeducted(deducted),
      subtotal(amt), taxRate(0.0), taxAmount(0.0),
      paymentMethod(PaymentMethod::Cash), paymentStatus(PaymentStatus::Unpaid),
      amountPaid(0.0), changeAmount(0.0),
      invoiceNumber(OrderList::makeInvoiceNumber(id)),
      deductedHead(nullptr), next(nullptr) {}

OrderNode::~OrderNode() {
    while (deductedHead != nullptr) {
        DeductedItemNode* doomed = deductedHead;
        deductedHead = deductedHead->next;
        delete doomed;
    }
}

static OrderRecord toRecord(const OrderNode& n) {
    return OrderRecord{n.orderId, n.customer, n.coffee, n.barista, n.status,
                       n.amount, n.placedAt, n.quantity, n.stockDeducted,
                       n.subtotal, n.taxRate, n.taxAmount,
                       n.paymentMethod, n.paymentStatus,
                       n.amountPaid, n.changeAmount, n.invoiceNumber};
}

// -------------------------------------------------------- construction etc.
OrderList::OrderList() : head_(nullptr), tail_(nullptr), size_(0) {}

OrderList::~OrderList() { clear(); }

void OrderList::clear() {
    while (head_ != nullptr) {
        OrderNode* doomed = head_;
        head_ = head_->next;
        delete doomed;
    }
    tail_ = nullptr;
    size_ = 0;
}

void OrderList::swap(OrderList& other) noexcept {
    std::swap(head_, other.head_);
    std::swap(tail_, other.tail_);
    std::swap(size_, other.size_);
}

std::string OrderList::makeInvoiceNumber(int orderId) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "INV-%06d", orderId > 0 ? orderId : 0);
    return std::string(buf);
}

double OrderList::roundMoney(double v) {
    if (!std::isfinite(v)) return 0.0;
    const double r = std::round(v * 100.0) / 100.0;
    return (std::fabs(r) < kMoneyEps) ? 0.0 : r;
}

int OrderList::nextAvailableId() const {
    if (head_ == nullptr) return 101;
    int maxId = 0;
    for (OrderNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (cur->orderId > maxId) maxId = cur->orderId;
    }
    return maxId + 1;
}

// -------------------------------------------------------------- validation
void OrderList::validate(int id, const std::string& customer, const std::string& coffee, int quantity) {
    if (id <= 0)
        throw DSError("Order ID must be greater than zero.");
    const std::string c = util::trim(customer);
    const std::string k = util::trim(coffee);
    if (c.empty())
        throw DSError("Customer name cannot be empty.");
    if (k.empty())
        throw DSError("Coffee cannot be empty.");
    if (c.size() > kMaxText || k.size() > kMaxText)
        throw DSError("Customer and coffee names must be at most 60 characters.");
    if (quantity < 1 || quantity > 10000)
        throw DSError("Order quantity must be between 1 and 10000.");
}

void OrderList::validateBilling(double subtotal, double taxRate, PaymentMethod method,
                                PaymentStatus payStatus, double amountPaid,
                                double& outTaxAmount, double& outGrandTotal, double& outChange) {
    if (!std::isfinite(subtotal) || subtotal < 0.0)
        throw DSError("Subtotal must be a valid non-negative amount.");
    if (!std::isfinite(taxRate) || taxRate < 0.0 || taxRate > 100.0)
        throw DSError("Tax percentage must be between 0% and 100%.");
    if (!std::isfinite(amountPaid) || amountPaid < 0.0)
        throw DSError("Amount paid must be zero or a positive number.");

    outTaxAmount  = roundMoney(subtotal * (taxRate / 100.0));
    outGrandTotal = roundMoney(subtotal + outTaxAmount);
    outChange     = 0.0;

    if (payStatus == PaymentStatus::Paid) {
        if (amountPaid + kMoneyEps < outGrandTotal) {
            throw DSError("Cannot mark order as Paid: amount paid is less than the grand total.");
        }
        if (method == PaymentMethod::Cash) {
            outChange = roundMoney(std::max(0.0, amountPaid - outGrandTotal));
        }
    }
}

void OrderList::checkInsert(int id, const std::string& customer, const std::string& coffee, int quantity) const {
    validate(id, customer, coffee, quantity);
    if (findNode(id) != nullptr)
        throw DSError("Order ID " + std::to_string(id) + " already exists.");
}

void OrderList::checkPosition(int pos) const {
    if (pos < 1 || pos > size_ + 1)
        throw DSError("Position must be between 1 and " + std::to_string(size_ + 1) + ".");
}

OrderNode* OrderList::makeNode(int id, const std::string& customer, const std::string& coffee,
                               const std::string& barista, OrderStatus status,
                               double amount, std::time_t placedAt,
                               int quantity, bool stockDeducted) const {
    checkInsert(id, customer, coffee, quantity);
    if (util::trim(barista).empty())
        throw DSError("Barista name cannot be empty.");
    if (!std::isfinite(amount) || amount < 0.0)
        throw DSError("Order amount must be zero or a positive number.");
    if (placedAt == 0) placedAt = std::time(nullptr);
    auto* node = new OrderNode(id, util::trim(customer), util::trim(coffee), util::trim(barista),
                               status, roundMoney(amount), placedAt, quantity, stockDeducted);
    const double unit = (quantity > 0) ? (amount / quantity) : amount;
    node->items.addItem(util::trim(coffee), quantity, roundMoney(unit));
    node->subtotal = roundMoney(amount);
    return node;
}

void OrderList::insertPreparedNode(int pos, OrderNode* node) {
    if (pos <= 1 || head_ == nullptr) {
        node->next = head_;
        head_ = node;
        if (tail_ == nullptr) tail_ = node;
    } else if (pos > size_) {
        tail_->next = node;
        tail_ = node;
    } else {
        OrderNode* prev = head_;
        for (int i = 1; i < pos - 1; ++i) prev = prev->next;
        node->next = prev->next;
        prev->next = node;
    }
    ++size_;
}

// --------------------------------------------------------------- insertion
void OrderList::insertFront(int id, const std::string& customer, const std::string& coffee,
                            const std::string& barista, OrderStatus status,
                            double amount, std::time_t placedAt, int quantity, bool stockDeducted) {
    OrderNode* node = makeNode(id, customer, coffee, barista, status, amount, placedAt, quantity, stockDeducted);
    insertPreparedNode(1, node);
}

void OrderList::insertEnd(int id, const std::string& customer, const std::string& coffee,
                          const std::string& barista, OrderStatus status,
                          double amount, std::time_t placedAt, int quantity, bool stockDeducted) {
    OrderNode* node = makeNode(id, customer, coffee, barista, status, amount, placedAt, quantity, stockDeducted);
    insertPreparedNode(size_ + 1, node);
}

void OrderList::insertAt(int pos, int id, const std::string& customer, const std::string& coffee,
                         const std::string& barista, OrderStatus status,
                         double amount, std::time_t placedAt, int quantity, bool stockDeducted) {
    checkPosition(pos);
    OrderNode* node = makeNode(id, customer, coffee, barista, status, amount, placedAt, quantity, stockDeducted);
    insertPreparedNode(pos, node);
}

void OrderList::insertWithItems(int pos, int id, const std::string& customer,
                                const OrderItemList& items, const std::string& barista,
                                OrderStatus status, double taxRate,
                                PaymentMethod payMethod, PaymentStatus payStatus, double amountPaid,
                                bool stockDeducted, std::time_t placedAt,
                                const std::string& invoiceNo) {
    checkPosition(pos);
    if (items.isEmpty())
        throw DSError("Cart cannot be empty. Add at least one item.");
    const std::string summary = items.summaryLabel();
    const int totalQty = items.totalQuantity();
    checkInsert(id, customer, summary, totalQty);
    if (util::trim(barista).empty())
        throw DSError("Barista name cannot be empty.");

    const double sub = items.subtotal();
    double taxAmt = 0.0, grand = 0.0, chg = 0.0;
    validateBilling(sub, taxRate, payMethod, payStatus, amountPaid, taxAmt, grand, chg);

    if (placedAt == 0) placedAt = std::time(nullptr);
    auto* node = new OrderNode(id, util::trim(customer), summary, util::trim(barista),
                               status, grand, placedAt, totalQty, stockDeducted);
    node->items.copyFrom(items);
    node->subtotal      = sub;
    node->taxRate       = taxRate;
    node->taxAmount     = taxAmt;
    node->paymentMethod = payMethod;
    node->paymentStatus = payStatus;
    node->amountPaid    = (payStatus == PaymentStatus::Paid && payMethod == PaymentMethod::Card)
                              ? grand
                              : roundMoney(amountPaid);
    node->changeAmount  = chg;
    const std::string cleanInv = util::trim(invoiceNo);
    node->invoiceNumber = cleanInv.empty() ? makeInvoiceNumber(id) : cleanInv;

    insertPreparedNode(pos, node);
}

// ---------------------------------------------------------------- deletion
OrderRecord OrderList::deleteFront() {
    if (head_ == nullptr) throw DSError("The order list is empty.");
    OrderNode* doomed = head_;
    head_ = doomed->next;
    if (head_ == nullptr) tail_ = nullptr;
    OrderRecord rec = toRecord(*doomed);
    delete doomed;
    --size_;
    return rec;
}

OrderRecord OrderList::deleteEnd() {
    if (head_ == nullptr) throw DSError("The order list is empty.");
    if (head_->next == nullptr) return deleteFront();
    OrderNode* prev = head_;
    while (prev->next->next != nullptr) prev = prev->next;
    OrderNode* doomed = prev->next;
    prev->next = nullptr;
    tail_ = prev;
    OrderRecord rec = toRecord(*doomed);
    delete doomed;
    --size_;
    return rec;
}

OrderRecord OrderList::deleteById(int id) {
    if (head_ == nullptr) throw DSError("The order list is empty.");
    if (head_->orderId == id) return deleteFront();
    OrderNode* prev = head_;
    while (prev->next != nullptr && prev->next->orderId != id) prev = prev->next;
    if (prev->next == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");
    OrderNode* doomed = prev->next;
    prev->next = doomed->next;
    if (doomed == tail_) tail_ = prev;
    OrderRecord rec = toRecord(*doomed);
    delete doomed;
    --size_;
    return rec;
}

OrderRecord OrderList::deleteAt(int pos) {
    if (head_ == nullptr) throw DSError("The order list is empty.");
    if (pos < 1 || pos > size_)
        throw DSError("Position must be between 1 and " + std::to_string(size_) + ".");
    if (pos == 1)     return deleteFront();
    if (pos == size_) return deleteEnd();
    OrderNode* prev = head_;
    for (int i = 1; i < pos - 1; ++i) prev = prev->next;
    OrderNode* doomed = prev->next;
    prev->next = doomed->next;
    OrderRecord rec = toRecord(*doomed);
    delete doomed;
    --size_;
    return rec;
}

// ------------------------------------------------------------------- serve
OrderRecord OrderList::serveNext() {
    if (head_ == nullptr) throw DSError("The order list is empty.");
    OrderNode* cur = head_;
    while (cur != nullptr &&
           (cur->status == OrderStatus::Served || cur->status == OrderStatus::Cancelled)) {
        cur = cur->next;
    }
    if (cur == nullptr) throw DSError("All active orders have already been served.");
    cur->status = OrderStatus::Served;
    return toRecord(*cur);
}

// ---------------------------------------------------------- search / update
OrderNode* OrderList::findNode(int id) const {
    for (OrderNode* cur = head_; cur != nullptr; cur = cur->next)
        if (cur->orderId == id) return cur;
    return nullptr;
}

const OrderNode* OrderList::search(int id) const { return findNode(id); }

const OrderNode* OrderList::at(int pos) const {
    if (pos < 1 || pos > size_) return nullptr;
    const OrderNode* cur = head_;
    for (int i = 1; i < pos && cur != nullptr; ++i) cur = cur->next;
    return cur;
}

int OrderList::positionOf(int id) const {
    int pos = 1;
    for (OrderNode* cur = head_; cur != nullptr; cur = cur->next, ++pos)
        if (cur->orderId == id) return pos;
    return 0;
}

void OrderList::update(int id, const std::string& customer, const std::string& coffee,
                       OrderStatus status, double newAmount, int newQuantity) {
    if (head_ == nullptr) throw DSError("The order list is empty.");
    OrderNode* node = findNode(id);
    if (node == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");
    const int qty = (newQuantity > 0) ? newQuantity : node->quantity;
    validate(id, customer, coffee, qty);
    const bool itemChanged = !util::equalsIgnoreCase(node->coffee, coffee) || (qty != node->quantity);
    node->customer = util::trim(customer);
    node->coffee   = util::trim(coffee);
    node->status   = status;
    node->quantity = qty;
    if (std::isfinite(newAmount) && newAmount >= 0.0) {
        node->amount = roundMoney(newAmount);
    }
    if (itemChanged && node->items.lineCount() <= 1) {
        const double sub = (node->taxRate > 0.0)
            ? roundMoney(node->amount / (1.0 + node->taxRate / 100.0))
            : node->amount;
        node->subtotal  = sub;
        node->taxAmount = roundMoney(node->amount - sub);
        node->items.clear();
        node->items.addItem(node->coffee, qty, qty > 0 ? roundMoney(sub / qty) : sub);
    }
}

void OrderList::setStatus(int id, OrderStatus status) {
    if (head_ == nullptr) throw DSError("The order list is empty.");
    OrderNode* node = findNode(id);
    if (node == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");
    node->status = status;
}

void OrderList::setBilling(int id, double subtotal, double taxRate, double taxAmount, double grandTotal) {
    OrderNode* node = findNode(id);
    if (node == nullptr) return;
    node->subtotal  = roundMoney(subtotal);
    node->taxRate   = taxRate;
    node->taxAmount = roundMoney(taxAmount);
    node->amount    = roundMoney(grandTotal);
}

void OrderList::setPayment(int id, PaymentMethod method, PaymentStatus payStatus,
                           double amountPaid, double change) {
    OrderNode* node = findNode(id);
    if (node == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");
    double taxAmt = 0.0, grand = 0.0, chg = 0.0;
    validateBilling(node->subtotal, node->taxRate, method, payStatus, amountPaid, taxAmt, grand, chg);
    node->paymentMethod = method;
    node->paymentStatus = payStatus;
    node->amountPaid    = (payStatus == PaymentStatus::Paid && method == PaymentMethod::Card)
                              ? grand
                              : roundMoney(amountPaid);
    node->changeAmount  = (payStatus == PaymentStatus::Paid) ? roundMoney(change) : 0.0;
}

void OrderList::setInvoiceNumber(int id, const std::string& invoiceNumber) {
    OrderNode* node = findNode(id);
    if (node != nullptr && !util::trim(invoiceNumber).empty()) {
        node->invoiceNumber = util::trim(invoiceNumber);
    }
}

void OrderList::replaceItems(int id, const OrderItemList& items) {
    OrderNode* node = findNode(id);
    if (node == nullptr || items.isEmpty()) return;
    node->items.copyFrom(items);
    node->coffee   = node->items.summaryLabel();
    node->quantity = node->items.totalQuantity();
}

void OrderList::setStockDeducted(int id, bool deducted) {
    OrderNode* node = findNode(id);
    if (node != nullptr) node->stockDeducted = deducted;
}

void OrderList::addDeductedRecord(int id, const std::string& ingredient, double amount) {
    OrderNode* node = findNode(id);
    if (node == nullptr || amount <= 0.0) return;
    const std::string ing = util::trim(ingredient);
    if (ing.empty()) return;
    DeductedItemNode* tail = nullptr;
    for (DeductedItemNode* cur = node->deductedHead; cur != nullptr; cur = cur->next) {
        if (util::equalsIgnoreCase(cur->ingredient, ing)) {
            cur->amount += amount;
            return;
        }
        tail = cur;
    }
    auto* fresh = new DeductedItemNode(ing, amount);
    if (tail == nullptr) node->deductedHead = fresh;
    else                 tail->next = fresh;
}

void OrderList::clearDeductedRecords(int id) {
    OrderNode* node = findNode(id);
    if (node == nullptr) return;
    while (node->deductedHead != nullptr) {
        DeductedItemNode* doomed = node->deductedHead;
        node->deductedHead = doomed->next;
        delete doomed;
    }
}

void OrderList::traverseDeducted(int id, const std::function<void(const DeductedItemNode&)>& visit) const {
    const OrderNode* node = findNode(id);
    if (node == nullptr) return;
    for (DeductedItemNode* cur = node->deductedHead; cur != nullptr; cur = cur->next) visit(*cur);
}

int OrderList::renameBarista(const std::string& oldName, const std::string& newName) {
    const std::string fresh = util::trim(newName);
    if (fresh.empty()) throw DSError("Barista name cannot be empty.");
    int changed = 0;
    for (OrderNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (util::equalsIgnoreCase(cur->barista, oldName)) { cur->barista = fresh; ++changed; }
    }
    return changed;
}

int OrderList::renameCoffee(const std::string& oldName, const std::string& newName) {
    const std::string fresh = util::trim(newName);
    if (fresh.empty()) throw DSError("Coffee name cannot be empty.");
    int changed = 0;
    for (OrderNode* cur = head_; cur != nullptr; cur = cur->next) {
        const int itemRenamed = cur->items.renameItem(oldName, fresh);
        if (itemRenamed > 0) {
            cur->coffee = cur->items.summaryLabel();
            ++changed;
        } else if (util::equalsIgnoreCase(cur->coffee, oldName)) {
            cur->coffee = fresh;
            ++changed;
        }
    }
    return changed;
}

int OrderList::renameIngredientInDeducted(const std::string& oldName, const std::string& newName) {
    const std::string fresh = util::trim(newName);
    if (fresh.empty()) return 0;
    int changed = 0;
    for (OrderNode* o = head_; o != nullptr; o = o->next) {
        for (DeductedItemNode* d = o->deductedHead; d != nullptr; d = d->next) {
            if (util::equalsIgnoreCase(d->ingredient, oldName)) {
                d->ingredient = fresh;
                ++changed;
            }
        }
    }
    return changed;
}

void OrderList::traverse(const std::function<void(const OrderNode&)>& visit) const {
    for (OrderNode* cur = head_; cur != nullptr; cur = cur->next) visit(*cur);
}

} // namespace cn
