#pragma once
// ---------------------------------------------------------------------------
// OrderList : SINGLY linked list of customer orders, each containing a
// manually linked list of OrderItemNode (multi-item cart) and billing/payment.
// Positions are 1-based. Pure C++17, no Qt.
// ---------------------------------------------------------------------------
#include <ctime>
#include <functional>
#include <string>
#include "DSError.h"

namespace cn {

enum class OrderStatus   { Pending, Preparing, Ready, Served, Cancelled };
enum class PaymentMethod { Cash, Card };
enum class PaymentStatus { Unpaid, Paid };

const char*   statusToString(OrderStatus s);
OrderStatus   statusFromString(const std::string& text);          // throws DSError
const char*   paymentMethodToString(PaymentMethod m);
PaymentMethod paymentMethodFromString(const std::string& text);   // throws DSError
const char*   paymentStatusToString(PaymentStatus s);
PaymentStatus paymentStatusFromString(const std::string& text);   // throws DSError

// Single line item inside an order or cart (manual singly linked list).
struct OrderItemNode {
    std::string    name;
    int            quantity;
    double         unitPrice;
    OrderItemNode* next;

    OrderItemNode(std::string n, int qty, double price);
    double subtotal() const { return quantity * unitPrice; }
};

class OrderItemList {
public:
    OrderItemList();
    ~OrderItemList();
    OrderItemList(const OrderItemList&) = delete;
    OrderItemList& operator=(const OrderItemList&) = delete;

    void addItem(const std::string& name, int quantity, double unitPrice);
    void setQuantity(const std::string& name, int quantity);
    void increment(const std::string& name);
    void decrement(const std::string& name);
    void removeItem(const std::string& name);
    int  renameItem(const std::string& oldName, const std::string& newName);

    const OrderItemNode* search(const std::string& name) const;
    int         lineCount() const { return size_; }
    int         totalQuantity() const;
    double      subtotal() const;
    bool        isEmpty() const { return head_ == nullptr; }
    std::string summaryLabel() const;

    void clear();
    void swap(OrderItemList& other) noexcept;
    void copyFrom(const OrderItemList& src);
    void traverse(const std::function<void(const OrderItemNode&)>& visit) const;

private:
    OrderItemNode* head_;
    OrderItemNode* tail_;
    int            size_;

    OrderItemNode* findNode(const std::string& name) const;
};

// Tracks exact ingredient quantities deducted for an order so cancellation/deletion
// restores the exact amounts once (preventing double deduction / double restoration).
struct DeductedItemNode {
    std::string       ingredient;
    double            amount;
    DeductedItemNode* next;

    DeductedItemNode(std::string ing, double amt);
};

struct OrderNode {
    int               orderId;
    std::string       customer;
    std::string       coffee;        // primary/summary item display name
    std::string       barista;
    OrderStatus       status;
    double            amount;        // grand total (subtotal + taxAmount)
    std::time_t       placedAt;      // when the order was placed
    int               quantity;      // total cups/units across all items (>= 1)
    bool              stockDeducted; // true while deducted stock is held by this order
    OrderItemList     items;         // manually linked list of line items
    double            subtotal;
    double            taxRate;       // percentage (e.g., 5.0 = 5%)
    double            taxAmount;
    PaymentMethod     paymentMethod;
    PaymentStatus     paymentStatus;
    double            amountPaid;
    double            changeAmount;
    std::string       invoiceNumber;
    DeductedItemNode* deductedHead;  // linked list of deducted ingredients
    OrderNode*        next;

    OrderNode(int id, std::string cust, std::string cof, std::string bar, OrderStatus st,
              double amt = 0.0, std::time_t when = 0, int qty = 1, bool deducted = false);
    ~OrderNode();
    OrderNode(const OrderNode&) = delete;
    OrderNode& operator=(const OrderNode&) = delete;
};

// Plain copy of a node's summary data, returned by delete/serve operations.
struct OrderRecord {
    int           orderId;
    std::string   customer;
    std::string   coffee;
    std::string   barista;
    OrderStatus   status;
    double        amount;
    std::time_t   placedAt;
    int           quantity;
    bool          stockDeducted;
    double        subtotal;
    double        taxRate;
    double        taxAmount;
    PaymentMethod paymentMethod;
    PaymentStatus paymentStatus;
    double        amountPaid;
    double        changeAmount;
    std::string   invoiceNumber;
};

class OrderList {
public:
    OrderList();
    ~OrderList();
    OrderList(const OrderList&) = delete;
    OrderList& operator=(const OrderList&) = delete;

    static std::string makeInvoiceNumber(int orderId);
    static double roundMoney(double v);

    // ---- validation helpers
    static void validate(int id, const std::string& customer, const std::string& coffee, int quantity = 1);
    static void validateBilling(double subtotal, double taxRate, PaymentMethod method,
                                PaymentStatus payStatus, double amountPaid,
                                double& outTaxAmount, double& outGrandTotal, double& outChange);
    void checkInsert(int id, const std::string& customer, const std::string& coffee, int quantity = 1) const;
    void checkPosition(int pos) const;                 // valid: 1 .. count()+1

    // ---- single-item insertion (preserves Phase 1/2 compatibility)
    void insertFront(int id, const std::string& customer, const std::string& coffee,
                     const std::string& barista, OrderStatus status = OrderStatus::Pending,
                     double amount = 0.0, std::time_t placedAt = 0,
                     int quantity = 1, bool stockDeducted = false);
    void insertEnd  (int id, const std::string& customer, const std::string& coffee,
                     const std::string& barista, OrderStatus status = OrderStatus::Pending,
                     double amount = 0.0, std::time_t placedAt = 0,
                     int quantity = 1, bool stockDeducted = false);
    void insertAt   (int pos, int id, const std::string& customer, const std::string& coffee,
                     const std::string& barista, OrderStatus status = OrderStatus::Pending,
                     double amount = 0.0, std::time_t placedAt = 0,
                     int quantity = 1, bool stockDeducted = false);

    // ---- multi-item insertion with full billing & payment details
    void insertWithItems(int pos, int id, const std::string& customer,
                         const OrderItemList& items, const std::string& barista,
                         OrderStatus status, double taxRate,
                         PaymentMethod payMethod, PaymentStatus payStatus, double amountPaid,
                         bool stockDeducted = false, std::time_t placedAt = 0,
                         const std::string& invoiceNo = "");

    // ---- deletion
    OrderRecord deleteFront();
    OrderRecord deleteEnd();
    OrderRecord deleteAt(int pos);
    OrderRecord deleteById(int id);

    // ---- serve: marks the first active order (Pending/Preparing/Ready) as Served
    OrderRecord serveNext();

    // ---- search / update
    const OrderNode* search(int id) const;
    const OrderNode* at(int pos) const;
    const OrderNode* front() const { return head_; }
    const OrderNode* back()  const { return tail_; }
    int  positionOf(int id) const;
    void update(int id, const std::string& customer, const std::string& coffee, OrderStatus status,
                double newAmount = -1.0, int newQuantity = -1);
    void setStatus(int id, OrderStatus status);
    void setBilling(int id, double subtotal, double taxRate, double taxAmount, double grandTotal);
    void setPayment(int id, PaymentMethod method, PaymentStatus payStatus, double amountPaid, double change);
    void setInvoiceNumber(int id, const std::string& invoiceNumber);
    void replaceItems(int id, const OrderItemList& items);
    void setStockDeducted(int id, bool deducted);
    void addDeductedRecord(int id, const std::string& ingredient, double amount);
    void clearDeductedRecords(int id);
    void traverseDeducted(int id, const std::function<void(const DeductedItemNode&)>& visit) const;
    int  renameBarista(const std::string& oldName, const std::string& newName);
    int  renameCoffee (const std::string& oldName, const std::string& newName);
    int  renameIngredientInDeducted(const std::string& oldName, const std::string& newName);

    // ---- misc
    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    int  nextAvailableId() const;
    void clear();
    void swap(OrderList& other) noexcept;
    void traverse(const std::function<void(const OrderNode&)>& visit) const;

private:
    OrderNode* head_;
    OrderNode* tail_;
    int        size_;

    OrderNode* findNode(int id) const;
    OrderNode* makeNode(int id, const std::string& customer, const std::string& coffee,
                        const std::string& barista, OrderStatus status,
                        double amount, std::time_t placedAt, int quantity, bool stockDeducted) const;
    void insertPreparedNode(int pos, OrderNode* node);
};

} // namespace cn
