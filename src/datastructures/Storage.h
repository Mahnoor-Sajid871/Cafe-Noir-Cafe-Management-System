#pragma once
// ---------------------------------------------------------------------------
// Storage : Pure C++17 file persistence for OrderList, MenuList, BaristaList,
// InventoryList, CategoryList, and billing settings (supports V1, V2, and V3).
// No Qt dependencies and no STL containers storing records.
// ---------------------------------------------------------------------------
#include <string>
#include "BaristaList.h"
#include "CategoryList.h"
#include "InventoryList.h"
#include "MenuList.h"
#include "OrderList.h"

namespace cn {

class Storage {
public:
    // Full Phase 3 persistence (CAFENOIR_DATA_V3) including taxRate, cart items, billing & payment
    static void save(const std::string&   filePath,
                     const OrderList&     orders,
                     const MenuList&      menu,
                     const BaristaList&   baristas,
                     const InventoryList& inventory,
                     const CategoryList&  categories,
                     double               taxRate);

    // Transactional load supporting CAFENOIR_DATA_V1, V2, and V3.
    static void load(const std::string& filePath,
                     OrderList&         orders,
                     MenuList&          menu,
                     BaristaList&       baristas,
                     InventoryList&     inventory,
                     CategoryList&      categories,
                     double&            taxRate);

    // Phase 2 overloads (default taxRate 5.0%)
    static void save(const std::string&   filePath,
                     const OrderList&     orders,
                     const MenuList&      menu,
                     const BaristaList&   baristas,
                     const InventoryList& inventory,
                     const CategoryList&  categories);

    static void load(const std::string& filePath,
                     OrderList&         orders,
                     MenuList&          menu,
                     BaristaList&       baristas,
                     InventoryList&     inventory,
                     CategoryList&      categories);

    // Phase 1 convenience overloads
    static void save(const std::string& filePath,
                     const OrderList&   orders,
                     const MenuList&    menu,
                     const BaristaList& baristas);

    static void load(const std::string& filePath,
                     OrderList&         orders,
                     MenuList&          menu,
                     BaristaList&       baristas);
};

} // namespace cn
