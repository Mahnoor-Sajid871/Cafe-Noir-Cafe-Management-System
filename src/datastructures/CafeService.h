#pragma once
// ---------------------------------------------------------------------------
// CafeService : Pure C++17 transactional operations connecting OrderList,
// OrderItemList (multi-item cart), MenuList, BaristaList, and InventoryList.
// ---------------------------------------------------------------------------
#include <string>
#include "BaristaList.h"
#include "InventoryList.h"
#include "MenuList.h"
#include "OrderList.h"

namespace cn {

enum class InsertLocation { Front = 0, End = 1, Position = 2 };

class CafeService {
public:
    // Single-item order (preserves Phase 2 API; creates a 1-item OrderItemList).
    static void placeOrder(OrderList&         orders,
                           const MenuList&    menu,
                           BaristaList&       baristas,
                           InventoryList&     inventory,
                           int                id,
                           const std::string& customer,
                           const std::string& coffee,
                           int                quantity,
                           OrderStatus        status,
                           InsertLocation     location,
                           int                position = 1,
                           double             taxRate = 0.0,
                           PaymentMethod      payMethod = PaymentMethod::Cash,
                           PaymentStatus      payStatus = PaymentStatus::Unpaid,
                           double             amountPaid = 0.0);

    // Multi-item cart order with tax, billing, payment, and aggregated stock deduction.
    static void placeCartOrder(OrderList&           orders,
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
                               double               amountPaid);

    static void updateOrder(OrderList&         orders,
                            const MenuList&    menu,
                            InventoryList&     inventory,
                            int                id,
                            const std::string& newCustomer,
                            const std::string& newCoffee,
                            int                newQuantity,
                            OrderStatus        newStatus);

    static void changeOrderStatus(OrderList&      orders,
                                  const MenuList& menu,
                                  InventoryList&  inventory,
                                  int             id,
                                  OrderStatus     newStatus);

    static void settlePayment(OrderList&    orders,
                              int           id,
                              PaymentMethod method,
                              double        amountPaid);

    static OrderRecord deleteOrderById(OrderList& orders, InventoryList& inventory, int id);
    static OrderRecord deleteOrderFront(OrderList& orders, InventoryList& inventory);
    static OrderRecord deleteOrderEnd  (OrderList& orders, InventoryList& inventory);
    static OrderRecord deleteOrderAt   (OrderList& orders, InventoryList& inventory, int pos);
};

} // namespace cn
