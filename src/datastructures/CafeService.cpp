#include "CafeService.h"
#include "StringUtil.h"
#include <cstdio>

namespace cn {

namespace {

const double kEps = 1e-9;

std::string formatQty(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.4g", v);
    return std::string(buf);
}

// Manual singly linked list used to aggregate total required ingredients across
// every line item in a multi-item order (zero STL containers).
struct NeededNode {
    std::string ingredient;
    double      needed;
    NeededNode* next;
    NeededNode(std::string ing, double n) : ingredient(std::move(ing)), needed(n), next(nullptr) {}
};

class NeededList {
public:
    NeededNode* head = nullptr;
    NeededNode* tail = nullptr;

    ~NeededList() {
        while (head != nullptr) {
            NeededNode* doomed = head;
            head = head->next;
            delete doomed;
        }
    }

    void add(const std::string& ingredient, double amount) {
        if (amount <= kEps) return;
        for (NeededNode* cur = head; cur != nullptr; cur = cur->next) {
            if (util::equalsIgnoreCase(cur->ingredient, ingredient)) {
                cur->needed += amount;
                return;
            }
        }
        auto* node = new NeededNode(ingredient, amount);
        if (tail == nullptr) head = tail = node;
        else { tail->next = node; tail = node; }
    }
};

double findOldDeducted(const OrderNode* order, const std::string& ingredient) {
    if (order == nullptr) return 0.0;
    double sum = 0.0;
    for (const DeductedItemNode* d = order->deductedHead; d != nullptr; d = d->next) {
        if (util::equalsIgnoreCase(d->ingredient, ingredient)) sum += d->amount;
    }
    return sum;
}

void buildNeededForItems(const OrderItemList& items, const MenuList& menu, NeededList& out) {
    items.traverse([&](const OrderItemNode& item) {
        const MenuNode* menuItem = menu.search(item.name);
        if (menuItem == nullptr) return;
        for (const RecipeItemNode* r = menuItem->recipeHead; r != nullptr; r = r->next) {
            out.add(r->ingredient, r->amountPerUnit * item.quantity);
        }
    });
}

void verifyNeededStock(const NeededList&    needed,
                       const InventoryList& inventory,
                       const OrderNode*     creditOrder,
                       const std::string&   contextName) {
    for (const NeededNode* n = needed.head; n != nullptr; n = n->next) {
        const IngredientNode* ing = inventory.search(n->ingredient);
        if (ing == nullptr) {
            throw DSError("Ingredient '" + n->ingredient + "' (required by '" +
                          contextName + "') is missing from inventory.");
        }
        const double available = ing->quantity + (creditOrder ? findOldDeducted(creditOrder, n->ingredient) : 0.0);
        if (available + kEps < n->needed) {
            throw DSError("Insufficient stock for '" + ing->name + "': need " +
                          formatQty(n->needed) + " " + ing->unit + ", available " +
                          formatQty(available) + " " + ing->unit + ".");
        }
    }
}

void deductNeededStock(const NeededList& needed,
                       InventoryList&    inventory,
                       OrderList&        orders,
                       int               orderId) {
    for (const NeededNode* n = needed.head; n != nullptr; n = n->next) {
        inventory.deductStock(n->ingredient, n->needed);
        orders.addDeductedRecord(orderId, n->ingredient, n->needed);
    }
}

void restoreOrderStock(const OrderNode* order, InventoryList& inventory, OrderList& orders) {
    if (order == nullptr || !order->stockDeducted) return;
    orders.traverseDeducted(order->orderId, [&](const DeductedItemNode& d) {
        inventory.restoreStock(d.ingredient, d.amount);
    });
    orders.clearDeductedRecords(order->orderId);
    orders.setStockDeducted(order->orderId, false);
}

int insertPosFromLocation(const OrderList& orders, InsertLocation loc, int pos) {
    if (loc == InsertLocation::Front) return 1;
    if (loc == InsertLocation::End)   return orders.count() + 1;
    orders.checkPosition(pos);
    return pos;
}

} // namespace

void CafeService::placeOrder(OrderList&         orders,
                             const MenuList&    menu,
                             BaristaList&       baristas,
                             InventoryList&     inventory,
                             int                id,
                             const std::string& customer,
                             const std::string& coffee,
                             int                quantity,
                             OrderStatus        status,
                             InsertLocation     location,
                             int                position,
                             double             taxRate,
                             PaymentMethod      payMethod,
                             PaymentStatus      payStatus,
                             double             amountPaid) {
    if (menu.isEmpty())
        throw DSError("The menu is empty. Add a coffee to the menu first.");
    if (util::trim(coffee).empty())
        throw DSError("Please choose a coffee from the menu.");
    const MenuNode* menuItem = menu.search(coffee);
    if (menuItem == nullptr)
        throw DSError("'" + util::trim(coffee) + "' is not on the menu.");
    if (quantity < 1 || quantity > 10000)
        throw DSError("Order quantity must be between 1 and 10000.");

    OrderItemList singleCart;
    singleCart.addItem(menuItem->name, quantity, menuItem->price);

    placeCartOrder(orders, menu, baristas, inventory,
                   id, customer, singleCart, status, location, position,
                   taxRate, payMethod, payStatus, amountPaid);
}

void CafeService::placeCartOrder(OrderList&           orders,
                                 const MenuList&      menu,
                                 BaristaList&         baristas,
                                 InventoryList&       inventory,
                                 int                  id,
                                 const std::string&   customer,
                                 const OrderItemList& cart,
                                 OrderStatus          status,
                                 InsertLocation       location,
                                 int                  position,
                                 double               taxRate,
                                 PaymentMethod        payMethod,
                                 PaymentStatus        payStatus,
                                 double               amountPaid) {
    if (menu.isEmpty())
        throw DSError("The menu is empty. Add items to the menu first.");
    if (cart.isEmpty())
        throw DSError("The cart is empty. Add at least one item.");

    // Build canonical item list with current menu prices and validate all items exist.
    OrderItemList resolvedCart;
    cart.traverse([&](const OrderItemNode& ci) {
        const MenuNode* m = menu.search(ci.name);
        if (m == nullptr) {
            throw DSError("'" + ci.name + "' is not on the menu.");
        }
        resolvedCart.addItem(m->name, ci.quantity, m->price);
    });

    const std::string summary = resolvedCart.summaryLabel();
    const int totalQty = resolvedCart.totalQuantity();
    orders.checkInsert(id, customer, summary, totalQty);
    if (baristas.isEmpty())
        throw DSError("No baristas available. Add a barista first.");
    const int insertPos = insertPosFromLocation(orders, location, position);

    // Validate billing & payment before mutating stock or rotation.
    double taxAmt = 0.0, grand = 0.0, chg = 0.0;
    OrderList::validateBilling(resolvedCart.subtotal(), taxRate, payMethod, payStatus, amountPaid,
                               taxAmt, grand, chg);

    const bool deductNow = (status != OrderStatus::Cancelled);
    NeededList needed;
    if (deductNow) {
        buildNeededForItems(resolvedCart, menu, needed);
        verifyNeededStock(needed, inventory, nullptr, summary);
    }

    // All validations passed; commit atomically.
    const std::string barista = baristas.assign();
    orders.insertWithItems(insertPos, id, customer, resolvedCart, barista,
                           status, taxRate, payMethod, payStatus, amountPaid, deductNow);

    if (deductNow) {
        deductNeededStock(needed, inventory, orders, id);
    }
}

void CafeService::updateOrder(OrderList&         orders,
                              const MenuList&    menu,
                              InventoryList&     inventory,
                              int                id,
                              const std::string& newCustomer,
                              const std::string& newCoffee,
                              int                newQuantity,
                              OrderStatus        newStatus) {
    if (orders.isEmpty()) throw DSError("The order list is empty.");
    const OrderNode* node = orders.search(id);
    if (node == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");

    OrderList::validate(id, newCustomer, newCoffee, newQuantity);

    const bool isMultiItem   = (node->items.lineCount() > 1);
    const bool coffeeChanged = !isMultiItem && !util::equalsIgnoreCase(newCoffee, node->coffee);
    const bool qtyChanged    = !isMultiItem && (newQuantity != node->quantity);

    const MenuNode* newMenu = menu.search(newCoffee);
    if (coffeeChanged && newMenu == nullptr)
        throw DSError("'" + util::trim(newCoffee) + "' is not on the menu.");

    const std::string canonicalCoffee = isMultiItem
        ? node->coffee
        : (newMenu ? newMenu->name : node->coffee);
    const int effectiveQty = isMultiItem ? node->quantity : newQuantity;

    double newSub   = node->subtotal;
    double newTax   = node->taxAmount;
    double newGrand = node->amount;
    OrderItemList targetItems;

    if (isMultiItem) {
        targetItems.copyFrom(node->items);
    } else if (coffeeChanged || qtyChanged) {
        const double unitPrice = newMenu
            ? newMenu->price
            : (node->quantity > 0 ? node->subtotal / node->quantity : node->subtotal);
        targetItems.addItem(canonicalCoffee, effectiveQty, unitPrice);
        newSub = targetItems.subtotal();
        double chg = 0.0;
        OrderList::validateBilling(newSub, node->taxRate, node->paymentMethod,
                                   PaymentStatus::Unpaid, 0.0, newTax, newGrand, chg);
    } else {
        targetItems.copyFrom(node->items);
    }

    const bool wasDeducted    = node->stockDeducted;
    const bool willBeDeducted = (newStatus != OrderStatus::Cancelled);

    NeededList needed;
    if (willBeDeducted) {
        buildNeededForItems(targetItems, menu, needed);
    }

    if (!wasDeducted && willBeDeducted) {
        verifyNeededStock(needed, inventory, nullptr, canonicalCoffee);
        orders.update(id, newCustomer, canonicalCoffee, newStatus, newGrand, effectiveQty);
        if (!isMultiItem && (coffeeChanged || qtyChanged)) {
            orders.replaceItems(id, targetItems);
            orders.setBilling(id, newSub, node->taxRate, newTax, newGrand);
        }
        orders.setStockDeducted(id, true);
        deductNeededStock(needed, inventory, orders, id);
    } else if (wasDeducted && !willBeDeducted) {
        restoreOrderStock(node, inventory, orders);
        orders.update(id, newCustomer, canonicalCoffee, newStatus, newGrand, effectiveQty);
        if (!isMultiItem && (coffeeChanged || qtyChanged)) {
            orders.replaceItems(id, targetItems);
            orders.setBilling(id, newSub, node->taxRate, newTax, newGrand);
        }
    } else if (wasDeducted && willBeDeducted && (coffeeChanged || qtyChanged)) {
        verifyNeededStock(needed, inventory, node, canonicalCoffee);
        restoreOrderStock(node, inventory, orders);
        orders.update(id, newCustomer, canonicalCoffee, newStatus, newGrand, effectiveQty);
        orders.replaceItems(id, targetItems);
        orders.setBilling(id, newSub, node->taxRate, newTax, newGrand);
        orders.setStockDeducted(id, true);
        deductNeededStock(needed, inventory, orders, id);
    } else {
        orders.update(id, newCustomer, canonicalCoffee, newStatus, newGrand, effectiveQty);
    }

    // Keep payment status consistent if grand total grew above already-paid cash/card.
    const OrderNode* updated = orders.search(id);
    if (updated != nullptr && updated->paymentStatus == PaymentStatus::Paid) {
        if (updated->amountPaid + 1e-6 < updated->amount) {
            orders.setPayment(id, updated->paymentMethod, PaymentStatus::Unpaid, updated->amountPaid, 0.0);
        } else if (updated->paymentMethod == PaymentMethod::Cash) {
            const double chg = OrderList::roundMoney(updated->amountPaid - updated->amount);
            orders.setPayment(id, PaymentMethod::Cash, PaymentStatus::Paid, updated->amountPaid, chg);
        }
    }
}

void CafeService::changeOrderStatus(OrderList&      orders,
                                    const MenuList& menu,
                                    InventoryList&  inventory,
                                    int             id,
                                    OrderStatus     newStatus) {
    if (orders.isEmpty()) throw DSError("The order list is empty.");
    const OrderNode* node = orders.search(id);
    if (node == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");
    updateOrder(orders, menu, inventory, id, node->customer, node->coffee, node->quantity, newStatus);
}

void CafeService::settlePayment(OrderList&    orders,
                                int           id,
                                PaymentMethod method,
                                double        amountPaid) {
    if (orders.isEmpty()) throw DSError("The order list is empty.");
    const OrderNode* node = orders.search(id);
    if (node == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");
    if (node->status == OrderStatus::Cancelled)
        throw DSError("Cannot accept payment for a Cancelled order.");

    double taxAmt = 0.0, grand = 0.0, chg = 0.0;
    OrderList::validateBilling(node->subtotal, node->taxRate, method, PaymentStatus::Paid,
                               amountPaid, taxAmt, grand, chg);
    orders.setPayment(id, method, PaymentStatus::Paid,
                      method == PaymentMethod::Card ? grand : amountPaid, chg);
}

OrderRecord CafeService::deleteOrderById(OrderList& orders, InventoryList& inventory, int id) {
    if (orders.isEmpty()) throw DSError("The order list is empty.");
    const OrderNode* node = orders.search(id);
    if (node == nullptr)
        throw DSError("Order ID " + std::to_string(id) + " was not found.");
    restoreOrderStock(node, inventory, orders);
    return orders.deleteById(id);
}

OrderRecord CafeService::deleteOrderFront(OrderList& orders, InventoryList& inventory) {
    if (orders.isEmpty()) throw DSError("The order list is empty.");
    restoreOrderStock(orders.front(), inventory, orders);
    return orders.deleteFront();
}

OrderRecord CafeService::deleteOrderEnd(OrderList& orders, InventoryList& inventory) {
    if (orders.isEmpty()) throw DSError("The order list is empty.");
    restoreOrderStock(orders.back(), inventory, orders);
    return orders.deleteEnd();
}

OrderRecord CafeService::deleteOrderAt(OrderList& orders, InventoryList& inventory, int pos) {
    if (orders.isEmpty()) throw DSError("The order list is empty.");
    if (pos < 1 || pos > orders.count())
        throw DSError("Position must be between 1 and " + std::to_string(orders.count()) + ".");
    restoreOrderStock(orders.at(pos), inventory, orders);
    return orders.deleteAt(pos);
}

} // namespace cn
