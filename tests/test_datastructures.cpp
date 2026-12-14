// Console tests for the three linked lists (no Qt). Build with CMake target
// "test_datastructures" or:  g++ -std=c++17 -fsanitize=address,undefined ...
#undef NDEBUG                      // make sure assert() is always active
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include <new>

#include "datastructures/OrderList.h"
#include "datastructures/MenuList.h"
#include "datastructures/BaristaList.h"
#include "datastructures/InventoryList.h"
#include "datastructures/CategoryList.h"
#include "datastructures/CafeService.h"
#include "datastructures/Storage.h"
#include "datastructures/Analytics.h"

using namespace cn;

// ------------------------------------------------ built-in leak detector
// Counts every heap allocation/free so each test can prove it freed all of its
// nodes, independent of valgrind / LeakSanitizer availability.
static long g_liveAllocations = 0;
void* operator new(std::size_t n) {
    void* p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    ++g_liveAllocations;
    return p;
}
void operator delete(void* p) noexcept { if (p) { --g_liveAllocations; std::free(p); } }
void operator delete(void* p, std::size_t) noexcept { if (p) { --g_liveAllocations; std::free(p); } }
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }

template <class F>
static void expectNoLeak(const char* name, F test) {
    const long before = g_liveAllocations;
    test();
    const long leaked = g_liveAllocations - before;
    if (leaked != 0) std::cerr << "LEAK in " << name << ": " << leaked << " allocation(s) not freed\n";
    assert(leaked == 0);
}

static void testLeakDetectorItself() {              // proves the detector really counts
    const long before = g_liveAllocations;
    int* p = new int(1);
    assert(g_liveAllocations == before + 1);
    delete p;
    assert(g_liveAllocations == before);
}

// ---------------------------------------------------------------- helpers
template <class F>
static void expectError(F f, const char* what) {
    bool thrown = false;
    try { f(); } catch (const DSError&) { thrown = true; }
    if (!thrown) std::cerr << "EXPECTED DSError: " << what << "\n";
    assert(thrown);
}

static std::vector<int> ids(const OrderList& l) {
    std::vector<int> v;
    l.traverse([&](const OrderNode& n) { v.push_back(n.orderId); });
    return v;
}
static std::vector<std::string> fwd(const MenuList& l) {
    std::vector<std::string> v;
    l.traverseForward([&](const MenuNode& n) { v.push_back(n.name); });
    return v;
}
static std::vector<std::string> bwd(const MenuList& l) {
    std::vector<std::string> v;
    l.traverseBackward([&](const MenuNode& n) { v.push_back(n.name); });
    return v;
}
static std::vector<std::string> ring(const BaristaList& l) {
    std::vector<std::string> v;
    l.traverse([&](const BaristaNode& n, bool) { v.push_back(n.name); });
    return v;
}
static void checkMenuConsistent(const MenuList& l) {      // backward == reverse(forward)
    auto f = fwd(l), b = bwd(l);
    assert(f.size() == b.size());
    assert(static_cast<int>(f.size()) == l.count());
    for (std::size_t i = 0; i < f.size(); ++i) assert(f[i] == b[b.size() - 1 - i]);
}
using V = std::vector<int>;
using S = std::vector<std::string>;

// ----------------------------------------------------------------- orders
static void testOrders() {
    OrderList o;
    assert(o.isEmpty() && o.count() == 0);
    expectError([&] { o.deleteFront(); }, "deleteFront on empty");
    expectError([&] { o.deleteEnd(); },   "deleteEnd on empty");
    expectError([&] { o.deleteById(1); }, "deleteById on empty");
    expectError([&] { o.update(1, "a", "b", OrderStatus::Served); }, "update on empty");
    assert(o.search(1) == nullptr && o.positionOf(1) == 0);

    o.insertEnd(10, "Ann", "Latte", "Ali");
    o.insertEnd(20, "Bob", "Mocha", "Sara");
    o.insertFront(5, "Cy", "Espresso", "Hamza");
    assert(ids(o) == V({5, 10, 20}));
    o.insertAt(1, 1, "D", "x", "b");           // front
    o.insertAt(3, 7, "E", "x", "b");           // middle
    o.insertAt(o.count() + 1, 99, "F", "x", "b");   // end
    assert(ids(o) == V({1, 5, 7, 10, 20, 99}));
    assert(o.positionOf(7) == 3 && o.positionOf(99) == 6);

    // invalid input / duplicates leave the list untouched
    int before = o.count();
    expectError([&] { o.insertEnd(10, "Dup", "x", "b"); },  "duplicate id");
    expectError([&] { o.insertFront(0, "A", "x", "b"); },   "id 0");
    expectError([&] { o.insertFront(-4, "A", "x", "b"); },  "negative id");
    expectError([&] { o.insertFront(50, "  ", "x", "b"); }, "blank customer");
    expectError([&] { o.insertFront(50, "A", "", "b"); },   "blank coffee");
    expectError([&] { o.insertFront(50, "A", "x", " "); },  "blank barista");
    expectError([&] { o.insertAt(0, 50, "A", "x", "b"); },  "position 0");
    expectError([&] { o.insertAt(o.count() + 2, 50, "A", "x", "b"); }, "position too big");
    assert(o.count() == before && ids(o) == V({1, 5, 7, 10, 20, 99}));

    // search / update
    const OrderNode* n = o.search(10);
    assert(n && n->customer == "Ann" && n->barista == "Ali" && n->status == OrderStatus::Pending);
    o.update(10, "Anna", "Flat White", OrderStatus::Preparing);
    n = o.search(10);
    assert(n->customer == "Anna" && n->coffee == "Flat White" && n->status == OrderStatus::Preparing);
    assert(n->barista == "Ali");                              // barista is kept
    expectError([&] { o.update(12345, "a", "b", OrderStatus::Served); }, "update missing");
    expectError([&] { o.update(10, "", "b", OrderStatus::Served); },     "update blank");

    // rename helpers
    assert(o.renameBarista("ali", "Alina") == 1 && o.search(10)->barista == "Alina");
    assert(o.renameCoffee("Flat White", "FW") == 1 && o.search(10)->coffee == "FW");
    assert(o.renameBarista("nobody", "X") == 0);

    // deletions: middle, front, end, missing
    assert(o.deleteById(7).orderId == 7 && ids(o) == V({1, 5, 10, 20, 99}));
    assert(o.deleteById(1).orderId == 1 && ids(o) == V({5, 10, 20, 99}));    // head
    assert(o.deleteById(99).orderId == 99 && ids(o) == V({5, 10, 20}));      // tail
    expectError([&] { o.deleteById(777); }, "deleteById missing");
    assert(o.deleteFront().orderId == 5);
    assert(o.deleteEnd().orderId == 20);
    assert(o.count() == 1 && o.deleteEnd().orderId == 10 && o.isEmpty());   // single node

    // clear (also on an empty list), then reuse
    o.insertEnd(1, "a", "b", "c");
    o.insertEnd(2, "a", "b", "c");
    o.clear(); o.clear();
    assert(o.isEmpty() && o.count() == 0);
    o.insertEnd(3, "a", "b", "c");
    assert(ids(o) == V({3}));

    // status conversion
    assert(statusFromString("served") == OrderStatus::Served);
    assert(std::string(statusToString(OrderStatus::Preparing)) == "Preparing");
    expectError([] { statusFromString("Cooking"); }, "bad status");
}

// ------------------------------------------------------------------- menu
static void testMenu() {
    MenuList m;
    assert(m.isEmpty());
    expectError([&] { m.deleteFront(); }, "menu deleteFront empty");
    expectError([&] { m.deleteEnd(); },   "menu deleteEnd empty");
    expectError([&] { m.deleteByName("x"); }, "menu deleteByName empty");
    expectError([&] { m.update("a", "b", 1); }, "menu update empty");
    assert(fwd(m).empty() && bwd(m).empty());

    m.insertEnd("Latte", 350);
    m.insertEnd("Mocha", 420);
    m.insertFront("Espresso", 250);
    assert(fwd(m) == S({"Espresso", "Latte", "Mocha"}));
    assert(bwd(m) == S({"Mocha", "Latte", "Espresso"}));
    m.insertAt(2, "Cortado", 300);                    // middle (before Latte)
    m.insertAt(1, "Ristretto", 200);                  // front
    m.insertAt(m.count() + 1, "Affogato", 500);       // end
    assert(fwd(m) == S({"Ristretto", "Espresso", "Cortado", "Latte", "Mocha", "Affogato"}));
    checkMenuConsistent(m);
    assert(m.positionOf("latte") == 4);

    int before = m.count();
    expectError([&] { m.insertEnd("LATTE", 10); },  "duplicate (case-insensitive)");
    expectError([&] { m.insertEnd("", 10); },       "blank name");
    expectError([&] { m.insertEnd("Tea", 0); },     "zero price");
    expectError([&] { m.insertEnd("Tea", -5); },    "negative price");
    expectError([&] { m.insertEnd("Tea", std::nan("")); }, "NaN price");
    expectError([&] { m.insertEnd("Tea", std::numeric_limits<double>::infinity()); }, "inf price");
    expectError([&] { m.insertAt(0, "Tea", 5); },   "pos 0");
    expectError([&] { m.insertAt(before + 2, "Tea", 5); }, "pos too big");
    assert(m.count() == before);
    checkMenuConsistent(m);

    // update price, rename, rename to an existing name
    m.update("Latte", "Latte", 360);
    assert(m.search("Latte")->price == 360);
    m.update("Latte", "Caffe Latte", 365);
    assert(m.search("Latte") == nullptr && m.search("caffe latte")->price == 365);
    expectError([&] { m.update("Caffe Latte", "Mocha", 1); }, "rename to existing");
    expectError([&] { m.update("Nope", "X", 1); },           "update missing");
    expectError([&] { m.update("Mocha", "Mocha", -1); },     "update bad price");
    assert(m.search("Mocha")->price == 420);

    // deletes keep both directions consistent
    assert(m.deleteByName("Cortado").name == "Cortado"); checkMenuConsistent(m);
    assert(m.deleteFront().name == "Ristretto");          checkMenuConsistent(m);
    assert(m.deleteEnd().name == "Affogato");             checkMenuConsistent(m);
    assert(m.deleteByName("espresso").name == "Espresso");checkMenuConsistent(m);   // head
    expectError([&] { m.deleteByName("Ghost"); }, "delete missing");
    assert(fwd(m) == S({"Caffe Latte", "Mocha"}));
    assert(m.deleteByName("Mocha").name == "Mocha");                                // tail
    assert(m.count() == 1 && fwd(m) == bwd(m));
    assert(m.deleteFront().name == "Caffe Latte" && m.isEmpty());
    assert(fwd(m).empty() && bwd(m).empty());
    m.insertFront("Again", 1);                            // pointers were reset correctly
    assert(fwd(m) == S({"Again"}));

    m.insertEnd("B", 2); m.clear(); m.clear();
    assert(m.isEmpty() && m.count() == 0);
}

// --------------------------------------------------------------- baristas
static void testBaristas() {
    BaristaList b;
    assert(b.isEmpty() && b.duty() == nullptr);
    expectError([&] { b.deleteFront(); }, "barista deleteFront empty");
    expectError([&] { b.deleteEnd(); },   "barista deleteEnd empty");
    expectError([&] { b.deleteByName("x"); }, "barista deleteByName empty");
    expectError([&] { b.advance(); },     "advance empty");
    expectError([&] { b.assign(); },      "assign empty");
    expectError([&] { b.update("a", "b"); }, "barista update empty");
    assert(ring(b).empty());

    // single node: points to itself, assign() returns the same one forever
    b.insertEnd("Ali");
    assert(b.count() == 1 && b.duty()->name == "Ali");
    assert(b.assign() == "Ali" && b.assign() == "Ali");

    b.insertEnd("Sara");
    b.insertEnd("Hamza");
    b.insertFront("Zoya");                                   // ring: Zoya Ali Sara Hamza
    assert(ring(b) == S({"Zoya", "Ali", "Sara", "Hamza"}));
    assert(b.duty()->name == "Ali");                         // duty unchanged by insertFront

    // circular behaviour: one full lap returns to the start
    std::vector<std::string> lap;
    for (int i = 0; i < 4; ++i) lap.push_back(b.assign());
    assert(lap == S({"Ali", "Sara", "Hamza", "Zoya"}));
    assert(b.duty()->name == "Ali");
    assert(b.assign() == "Ali");                             // wrapped around
    b.advance();                                             // Sara -> Hamza
    assert(b.duty()->name == "Hamza");

    // duplicates / invalid
    int before = b.count();
    expectError([&] { b.insertEnd("ali"); },  "duplicate barista");
    expectError([&] { b.insertFront("  "); }, "blank barista");
    assert(b.count() == before);
    assert(b.positionOf("Sara") == 3 && b.positionOf("Nobody") == 0);

    // update
    b.update("Sara", "Sarah");
    assert(b.search("Sara") == nullptr && b.search("sarah") != nullptr);
    expectError([&] { b.update("Sarah", "Ali"); }, "rename to existing");
    expectError([&] { b.update("Ghost", "X"); },   "update missing");

    // delete the barista ON DUTY (Hamza): duty moves to the next (Zoya, wrapping)
    assert(b.duty()->name == "Hamza");
    assert(b.deleteByName("Hamza") == "Hamza");
    assert(b.duty()->name == "Zoya");
    assert(ring(b) == S({"Zoya", "Ali", "Sarah"}));
    // delete on-duty head
    assert(b.duty()->name == "Zoya");
    assert(b.deleteFront() == "Zoya");
    assert(b.duty()->name == "Ali" && ring(b) == S({"Ali", "Sarah"}));
    // put duty on the tail, then delete the tail: duty wraps to head
    b.advance();
    assert(b.duty()->name == "Sarah");
    assert(b.deleteEnd() == "Sarah");
    assert(b.duty()->name == "Ali" && ring(b) == S({"Ali"}));
    expectError([&] { b.deleteByName("Ghost"); }, "barista delete missing");
    // last barista: everything resets
    assert(b.deleteEnd() == "Ali");
    assert(b.isEmpty() && b.duty() == nullptr);
    expectError([&] { b.assign(); }, "assign after emptied");
    b.insertFront("New");                                     // pointers were reset correctly
    assert(b.duty()->name == "New" && b.assign() == "New");

    // deleting a NON-duty barista keeps duty untouched
    b.insertEnd("P"); b.insertEnd("Q");                       // ring: New P Q, duty = New
    assert(b.deleteByName("Q") == "Q" && b.duty()->name == "New");
    assert(ring(b) == S({"New", "P"}));

    b.clear(); b.clear();
    assert(b.isEmpty() && b.count() == 0 && b.duty() == nullptr);
}

// ------------------------------------------- integration: validate THEN assign
static void testIntegration() {
    OrderList orders; MenuList menu; BaristaList staff;
    menu.insertEnd("Latte", 350);
    staff.insertEnd("Ali"); staff.insertEnd("Sara");

    // same sequence the GUI performs when placing an order
    auto place = [&](int id, const std::string& cust, const std::string& coffee) {
        orders.checkInsert(id, cust, coffee);                 // 1) validate everything
        if (menu.search(coffee) == nullptr) throw DSError("not on menu");
        if (staff.isEmpty()) throw DSError("no baristas");
        std::string who = staff.assign();                     // 2) only now advance
        orders.insertEnd(id, cust, coffee, who);              // 3) insert
    };

    place(1, "Ann", "Latte");
    assert(orders.search(1)->barista == "Ali" && staff.duty()->name == "Sara");

    expectError([&] { place(1, "Dup", "Latte"); },   "dup id");          // failures must NOT
    expectError([&] { place(2, "", "Latte"); },      "blank customer");  // advance the rotation
    expectError([&] { place(3, "Bob", "Tea"); },     "coffee not on menu");
    assert(staff.duty()->name == "Sara" && orders.count() == 1);

    place(2, "Bob", "Latte");
    assert(orders.search(2)->barista == "Sara" && staff.duty()->name == "Ali");
}

// ----------------------------------------------- randomised stress (for ASan)
static void testStress() {
    std::srand(12345);
    OrderList o; MenuList m; BaristaList b;
    int nextId = 1;
    for (int i = 0; i < 4000; ++i) {
        int op = std::rand() % 10;
        std::string name = "n" + std::to_string(std::rand() % 40);
        try {
            switch (op) {
                case 0: o.insertFront(nextId++, "c", "k", "b"); break;
                case 1: o.insertEnd(nextId++, "c", "k", "b"); break;
                case 2: o.insertAt(1 + std::rand() % (o.count() + 1), nextId++, "c", "k", "b"); break;
                case 3: if (std::rand() % 2) o.deleteFront(); else o.deleteEnd(); break;
                case 4: o.deleteById(1 + std::rand() % nextId); break;
                case 5:
                    if (std::rand() % 2) m.insertFront(name, 1 + std::rand() % 99);
                    else m.insertAt(1 + std::rand() % (m.count() + 1), name, 5);
                    break;
                case 6: if (std::rand() % 2) m.deleteEnd(); else m.deleteByName(name); break;
                case 7: if (std::rand() % 2) b.insertFront(name); else b.insertEnd(name); break;
                case 8:
                    if (std::rand() % 3 == 0) b.deleteFront();
                    else if (std::rand() % 2) b.deleteEnd();
                    else b.deleteByName(name);
                    break;
                case 9: if (!b.isEmpty()) b.assign(); break;
            }
        } catch (const DSError&) { /* expected for random misses */ }
        checkMenuConsistent(m);
        assert(static_cast<int>(ring(b).size()) == b.count());
        assert(static_cast<int>(ids(o).size()) == o.count());
        assert(b.isEmpty() == (b.duty() == nullptr));
    }
    // heap-allocated lists destroyed with data inside (destructor must free all)
    auto* o2 = new OrderList; o2->insertEnd(1, "a", "b", "c"); delete o2;
    auto* m2 = new MenuList;  m2->insertEnd("a", 1);           delete m2;
    auto* b2 = new BaristaList; b2->insertEnd("a"); b2->insertEnd("b"); delete b2;
}

// ------------------------------------------- amount / date / image (dashboard data)
static void testAnalyticsFields() {
    OrderList o;
    o.insertEnd(1, "A", "Latte", "Ali", OrderStatus::Served, 350.0, 1000000);
    o.insertEnd(2, "B", "Mocha", "Sara");                       // defaults: amount 0, time = now
    assert(o.search(1)->amount == 350.0 && o.search(1)->placedAt == 1000000);
    assert(o.search(2)->amount == 0.0 && o.search(2)->placedAt != 0);
    expectError([&] { o.insertEnd(3, "C", "x", "b", OrderStatus::Pending, -1.0); }, "negative amount");
    expectError([&] { o.insertEnd(3, "C", "x", "b", OrderStatus::Pending, std::nan("")); }, "NaN amount");
    o.update(1, "A", "Mocha", OrderStatus::Served, 420.0);       // coffee changed -> new amount
    assert(o.search(1)->amount == 420.0);
    o.update(1, "A", "Mocha", OrderStatus::Served);              // no amount given -> keeps it
    assert(o.search(1)->amount == 420.0);
    OrderRecord r = o.deleteById(1);
    assert(r.amount == 420.0 && r.placedAt == 1000000);

    // serveNext: marks the first unserved order, never deletes
    OrderList q;
    expectError([&] { q.serveNext(); }, "serveNext on empty");
    q.insertEnd(1, "A", "x", "b", OrderStatus::Served, 10);
    q.insertEnd(2, "B", "x", "b", OrderStatus::Pending, 20);
    q.insertEnd(3, "C", "x", "b", OrderStatus::Preparing, 30);
    assert(q.serveNext().orderId == 2 && q.count() == 3);
    assert(q.search(2)->status == OrderStatus::Served);
    assert(q.serveNext().orderId == 3 && q.count() == 3);
    expectError([&] { q.serveNext(); }, "serveNext when all served");
    assert(q.count() == 3);

    MenuList m;
    m.insertEnd("Latte", 350, "latte.png");
    m.insertEnd("Mocha", 420);
    assert(m.search("latte")->imagePath == "latte.png");
    assert(m.search("Mocha")->imagePath.empty());
    m.setImage("Mocha", "mocha.jpg");
    assert(m.search("Mocha")->imagePath == "mocha.jpg");
    m.update("Mocha", "Mocha 2", 430);                           // update keeps the picture
    assert(m.search("Mocha 2")->imagePath == "mocha.jpg");
    m.setImage("Mocha 2", "");
    assert(m.search("Mocha 2")->imagePath.empty());
    expectError([&] { m.setImage("Nope", "x.png"); }, "setImage on missing item");
    MenuRecord mr = m.deleteByName("Latte");
    assert(mr.imagePath == "latte.png");
}

// ------------------------------------------- persistence & Phase 1 helpers
static void testPersistenceAndHelpers() {
    const std::string tmpFile = "cafenoir_test_storage.cn";
    const std::string badFile = "cafenoir_test_bad.cn";
    std::remove(tmpFile.c_str());
    std::remove(badFile.c_str());

    OrderList o;
    MenuList m;
    BaristaList b;

    // nextAvailableId() when empty and non-empty
    assert(o.nextAvailableId() == 101);
    m.insertEnd("Iced | Latte\\Special", 425.50, "C:\\Cafe\\img|1.png");
    m.insertEnd("Espresso", 250.0, "");

    b.insertEnd("Ali");
    b.insertEnd("Sara");
    b.insertEnd("Hamza");
    b.advance(); // duty -> Sara
    assert(b.duty()->name == "Sara");

    o.insertEnd(10, "Customer | One", "Iced | Latte\\Special", "Ali", OrderStatus::Served, 425.50, 1700000100);
    o.insertEnd(250, "Bob\\Jr", "Espresso", "Sara", OrderStatus::Preparing, 250.0, 1700000200);
    o.insertFront(5, "Ann", "Espresso", "Hamza", OrderStatus::Pending, 250.0, 1700000050);
    assert(o.nextAvailableId() == 251);

    // Save -> Load into fresh lists
    Storage::save(tmpFile, o, m, b);

    OrderList o2;
    MenuList m2;
    BaristaList b2;
    Storage::load(tmpFile, o2, m2, b2);

    assert(m2.count() == 2);
    assert(fwd(m2) == S({"Iced | Latte\\Special", "Espresso"}));
    assert(bwd(m2) == S({"Espresso", "Iced | Latte\\Special"}));
    assert(m2.search("Iced | Latte\\Special")->price == 425.50);
    assert(m2.search("Iced | Latte\\Special")->imagePath == "C:\\Cafe\\img|1.png");

    assert(b2.count() == 3);
    assert(ring(b2) == S({"Ali", "Sara", "Hamza"}));
    assert(b2.duty() != nullptr && b2.duty()->name == "Sara");

    assert(o2.count() == 3);
    assert(ids(o2) == V({5, 10, 250}));
    assert(o2.search(10)->customer == "Customer | One");
    assert(o2.search(10)->status == OrderStatus::Served);
    assert(o2.search(10)->amount == 425.50);
    assert(o2.search(10)->placedAt == 1700000100);
    assert(o2.search(250)->customer == "Bob\\Jr");
    assert(o2.search(250)->status == OrderStatus::Preparing);

    // tail_ consistency after loading and deleting/inserting
    assert(o2.deleteById(250).orderId == 250);
    o2.insertEnd(300, "Zara", "Espresso", "Sara", OrderStatus::Pending, 250.0, 1700000300);
    assert(ids(o2) == V({5, 10, 300}));
    assert(o2.deleteEnd().orderId == 300);
    assert(ids(o2) == V({5, 10}));

    // Corrupt file must throw DSError and leave o2/m2/b2 intact (transactional load)
    {
        std::FILE* bad = std::fopen(badFile.c_str(), "wb");
        assert(bad != nullptr);
        std::fputs("CAFENOIR_DATA_V1\n"
                   "MENU|Valid Coffee|100|\n"
                   "ORDER|not_a_number|Bob|Valid Coffee|Ali|Served|100|1700000000\n",
                   bad);
        std::fclose(bad);
    }
    expectError([&] { Storage::load(badFile, o2, m2, b2); }, "corrupt order id");
    assert(o2.count() == 2 && ids(o2) == V({5, 10}));
    assert(m2.count() == 2 && fwd(m2) == S({"Iced | Latte\\Special", "Espresso"}));
    assert(b2.count() == 3 && b2.duty()->name == "Sara");
    expectError([&] { Storage::load("does_not_exist_cn.cn", o2, m2, b2); }, "missing file");

    // Empty lists save/load round-trip
    o2.clear(); m2.clear(); b2.clear();
    Storage::save(tmpFile, o2, m2, b2);
    Storage::load(tmpFile, o, m, b);
    assert(o.isEmpty() && m.isEmpty() && b.isEmpty() && b.duty() == nullptr);

    std::remove(tmpFile.c_str());
    std::remove(badFile.c_str());
}

// ------------------------------------------- Phase 2 DS & CafeService tests
static void testPhase2Features() {
    // 1) CategoryList
    CategoryList cats;
    cats.seedDefaults();
    assert(cats.count() == 5);
    assert(cats.search("coffee") != nullptr);
    assert(cats.search("Snacks") != nullptr);
    expectError([&] { cats.insertEnd("COFFEE"); }, "duplicate category");
    cats.insertEnd("Bakery");
    cats.update("Bakery", "Pastries");
    assert(cats.search("Pastries") != nullptr);
    assert(cats.deleteByName("Pastries") == "Pastries");

    // 2) InventoryList
    InventoryList inv;
    inv.insertEnd("Coffee Beans", 500, "g", 100);
    inv.insertEnd("Fresh Milk", 1000, "ml", 200);
    inv.insertFront("Sugar", 50, "g", 100);       // low stock (50 <= 100)
    inv.insertEnd("Ice Cubes", 0, "pieces", 20);  // out of stock
    assert(inv.count() == 4);
    assert(inv.lowStockCount() == 1);
    assert(inv.outOfStockCount() == 1);
    inv.addStock("Sugar", 100);
    assert(inv.search("Sugar")->quantity == 150);
    assert(inv.lowStockCount() == 0);
    expectError([&] { inv.insertEnd("Water", 10, "liters", 5); }, "invalid unit");
    expectError([&] { inv.deductStock("Coffee Beans", 600); }, "insufficient stock");
    assert(inv.search("Coffee Beans")->quantity == 500);

    // 3) Menu recipes & categories
    MenuList menu;
    menu.insertEnd("Cappuccino", 380, "", "Coffee");
    menu.setRecipeItem("Cappuccino", "Coffee Beans", 20);
    menu.setRecipeItem("Cappuccino", "Fresh Milk", 150);
    assert(menu.recipeCount("Cappuccino") == 2);
    assert(menu.countByCategory("Coffee") == 1);

    // 4) Barista shifts + circular rotation preserved
    BaristaList baristas;
    baristas.insertEnd("Ali", "08:00", "16:00");
    baristas.insertEnd("Sara", "22:00", "06:00"); // overnight shift
    assert(BaristaList::isTimeInShift("08:00", "16:00", 12, 0));
    assert(!BaristaList::isTimeInShift("08:00", "16:00", 20, 0));
    assert(BaristaList::isTimeInShift("22:00", "06:00", 23, 30));
    assert(BaristaList::isTimeInShift("22:00", "06:00", 2, 15));
    assert(!BaristaList::isTimeInShift("22:00", "06:00", 12, 0));
    baristas.setShift("Ali", "09:00", "17:00");
    assert(baristas.search("Ali")->shiftStart == "09:00");

    // 5) CafeService: quantity deduction, insufficient stock, no double deduct/restore
    OrderList orders;
    CafeService::placeOrder(orders, menu, baristas, inv,
                            101, "Ayesha", "Cappuccino", 3, OrderStatus::Pending,
                            InsertLocation::End);
    // 3 * 20g = 60g deducted -> 440g; 3 * 150ml = 450ml deducted -> 550ml
    assert(orders.search(101)->quantity == 3);
    assert(orders.search(101)->amount == 1140.0);
    assert(orders.search(101)->stockDeducted);
    assert(orders.search(101)->barista == "Ali");
    assert(baristas.duty()->name == "Sara");
    assert(inv.search("Coffee Beans")->quantity == 440.0);
    assert(inv.search("Fresh Milk")->quantity == 550.0);

    // Insufficient stock must NOT touch inventory or barista duty_
    expectError([&] {
        CafeService::placeOrder(orders, menu, baristas, inv,
                                102, "Bilal", "Cappuccino", 10, OrderStatus::Pending,
                                InsertLocation::End);
    }, "insufficient milk for 10 cups");
    assert(orders.search(102) == nullptr);
    assert(inv.search("Coffee Beans")->quantity == 440.0);
    assert(inv.search("Fresh Milk")->quantity == 550.0);
    assert(baristas.duty()->name == "Sara");

    // Status updates (Pending -> Preparing -> Ready -> Served) do NOT double deduct
    CafeService::changeOrderStatus(orders, menu, inv, 101, OrderStatus::Preparing);
    CafeService::changeOrderStatus(orders, menu, inv, 101, OrderStatus::Ready);
    assert(orders.search(101)->status == OrderStatus::Ready);
    assert(inv.search("Coffee Beans")->quantity == 440.0);

    // Cancel restores once
    CafeService::changeOrderStatus(orders, menu, inv, 101, OrderStatus::Cancelled);
    assert(orders.search(101)->status == OrderStatus::Cancelled);
    assert(!orders.search(101)->stockDeducted);
    assert(inv.search("Coffee Beans")->quantity == 500.0);
    assert(inv.search("Fresh Milk")->quantity == 1000.0);

    // Deleting an already-cancelled order must NOT restore twice
    CafeService::deleteOrderById(orders, inv, 101);
    assert(inv.search("Coffee Beans")->quantity == 500.0);
    assert(inv.search("Fresh Milk")->quantity == 1000.0);

    // Deleting an active order restores once
    CafeService::placeOrder(orders, menu, baristas, inv,
                            103, "Usman", "Cappuccino", 2, OrderStatus::Pending,
                            InsertLocation::End);
    assert(inv.search("Coffee Beans")->quantity == 460.0);
    assert(inv.search("Fresh Milk")->quantity == 700.0);
    CafeService::deleteOrderById(orders, inv, 103);
    assert(inv.search("Coffee Beans")->quantity == 500.0);
    assert(inv.search("Fresh Milk")->quantity == 1000.0);

    // Re-place active order for V2 persistence round-trip
    CafeService::placeOrder(orders, menu, baristas, inv,
                            104, "Hina", "Cappuccino", 2, OrderStatus::Ready,
                            InsertLocation::End);
    const std::string v2File = "cafenoir_test_v2.cn";
    std::remove(v2File.c_str());
    Storage::save(v2File, orders, menu, baristas, inv, cats);

    OrderList oLoaded; MenuList mLoaded; BaristaList bLoaded;
    InventoryList iLoaded; CategoryList cLoaded;
    Storage::load(v2File, oLoaded, mLoaded, bLoaded, iLoaded, cLoaded);

    assert(cLoaded.count() == 5);
    assert(iLoaded.count() == 4);
    assert(iLoaded.search("Coffee Beans")->quantity == 460.0);
    assert(mLoaded.recipeCount("Cappuccino") == 2);
    assert(bLoaded.search("Ali")->shiftStart == "09:00");
    assert(oLoaded.search(104)->status == OrderStatus::Ready);
    assert(oLoaded.search(104)->quantity == 2);
    assert(oLoaded.search(104)->stockDeducted);

    // Cancelling the loaded order after restart restores the exact snapshot!
    CafeService::changeOrderStatus(oLoaded, mLoaded, iLoaded, 104, OrderStatus::Cancelled);
    assert(iLoaded.search("Coffee Beans")->quantity == 500.0);
    assert(iLoaded.search("Fresh Milk")->quantity == 1000.0);

    // serveNext skips Served and Cancelled
    assert(statusFromString("Ready") == OrderStatus::Ready);
    assert(statusFromString("Cancelled") == OrderStatus::Cancelled);
    expectError([&] { oLoaded.serveNext(); }, "serveNext skips cancelled");

    std::remove(v2File.c_str());
}

static void testPhase3BillingAndCart() {
    CategoryList cats;
    cats.insertEnd("Coffee");
    cats.insertEnd("Desserts");

    InventoryList inv;
    inv.insertEnd("Coffee Beans", 100.0, "g", 20.0);
    inv.insertEnd("Fresh Milk", 1000.0, "ml", 100.0);
    inv.insertEnd("Cocoa Powder", 80.0, "g", 10.0);

    MenuList menu;
    menu.insertEnd("Cappuccino", 4.50, "", "Coffee");
    menu.setRecipeItem("Cappuccino", "Coffee Beans", 18.0);
    menu.setRecipeItem("Cappuccino", "Fresh Milk", 150.0);

    menu.insertEnd("Espresso", 3.00, "", "Coffee");
    menu.setRecipeItem("Espresso", "Coffee Beans", 20.0);

    menu.insertEnd("Chocolate Brownie", 5.00, "", "Desserts");
    menu.setRecipeItem("Chocolate Brownie", "Cocoa Powder", 25.0);

    BaristaList baristas;
    baristas.insertEnd("Ali", "08:00", "16:00");
    baristas.insertEnd("Sara", "12:00", "20:00");

    OrderList orders;

    // 1. OrderItemList manual linked list operations & deep copy
    OrderItemList cart;
    cart.addItem("Cappuccino", 1, 4.50);
    cart.increment("Cappuccino");
    assert(cart.lineCount() == 1);
    assert(cart.totalQuantity() == 2);
    assert(std::fabs(cart.subtotal() - 9.00) < 1e-6);

    cart.addItem("Espresso", 3, 3.00);
    cart.decrement("Espresso");
    assert(cart.totalQuantity() == 4);
    assert(std::fabs(cart.subtotal() - 15.00) < 1e-6);

    cart.addItem("Chocolate Brownie", 1, 5.00);
    assert(cart.lineCount() == 3);
    assert(cart.totalQuantity() == 5);
    assert(std::fabs(cart.subtotal() - 20.00) < 1e-6);

    OrderItemList copyCart;
    copyCart.copyFrom(cart);
    copyCart.removeItem("Espresso");
    assert(copyCart.lineCount() == 2);
    assert(cart.lineCount() == 3);

    // 2. Aggregated multi-item inventory validation MUST block insufficient shared stock
    // Cart needs: Cappuccino x2 (36g beans) + Espresso x2 (40g beans) = 76g beans.
    // Let's try an oversized cart needing 6 Cappuccinos (108g > 100g) + 1 Brownie:
    OrderItemList tooBig;
    tooBig.addItem("Cappuccino", 4, 4.50); // 72g beans
    tooBig.addItem("Espresso", 2, 3.00);   // 40g beans -> total 112g > 100g!
    expectError([&] {
        CafeService::placeCartOrder(orders, menu, baristas, inv, 201, "Zara", tooBig,
                                    OrderStatus::Pending, InsertLocation::End, 1,
                                    10.0, PaymentMethod::Cash, PaymentStatus::Paid, 30.0);
    }, "aggregated Coffee Beans across 2 menu items exceeds stock");
    assert(orders.search(201) == nullptr);
    assert(inv.search("Coffee Beans")->quantity == 100.0);
    assert(inv.search("Fresh Milk")->quantity == 1000.0);
    assert(baristas.duty()->name == "Ali");

    // 3. Payment validation: Paid with insufficient amountPaid must fail without touching stock
    expectError([&] {
        CafeService::placeCartOrder(orders, menu, baristas, inv, 201, "Zara", cart,
                                    OrderStatus::Pending, InsertLocation::End, 1,
                                    10.0, PaymentMethod::Cash, PaymentStatus::Paid, 10.0);
    }, "underpaid order cannot be marked Paid");
    assert(orders.search(201) == nullptr);
    assert(inv.search("Coffee Beans")->quantity == 100.0);

    // Invalid tax rate rejected
    double tOut = 0, gOut = 0, cOut = 0;
    expectError([&] {
        OrderList::validateBilling(20.0, -5.0, PaymentMethod::Cash, PaymentStatus::Unpaid, 0.0, tOut, gOut, cOut);
    }, "negative tax rejected");
    expectError([&] {
        OrderList::validateBilling(20.0, 105.0, PaymentMethod::Cash, PaymentStatus::Unpaid, 0.0, tOut, gOut, cOut);
    }, "tax > 100 rejected");

    // 4. Valid multi-item cart placement: subtotal 20.00, 10% tax = 2.00, grand total = 22.00, paid 30.00 cash -> change 8.00
    CafeService::placeCartOrder(orders, menu, baristas, inv, 201, "Zara", cart,
                                OrderStatus::Pending, InsertLocation::End, 1,
                                10.0, PaymentMethod::Cash, PaymentStatus::Paid, 30.0);
    const OrderNode* o201 = orders.search(201);
    assert(o201 != nullptr);
    assert(o201->items.lineCount() == 3);
    assert(o201->quantity == 5);
    assert(std::fabs(o201->subtotal - 20.00) < 1e-6);
    assert(std::fabs(o201->taxRate - 10.0) < 1e-6);
    assert(std::fabs(o201->taxAmount - 2.00) < 1e-6);
    assert(std::fabs(o201->amount - 22.00) < 1e-6);
    assert(o201->paymentMethod == PaymentMethod::Cash);
    assert(o201->paymentStatus == PaymentStatus::Paid);
    assert(std::fabs(o201->amountPaid - 30.00) < 1e-6);
    assert(std::fabs(o201->changeAmount - 8.00) < 1e-6);
    assert(o201->invoiceNumber == "INV-000201");
    assert(o201->stockDeducted);
    // Deducted: Beans = 100 - (36 + 40) = 24g, Milk = 1000 - 300 = 700ml, Cocoa = 80 - 25 = 55g
    assert(std::fabs(inv.search("Coffee Beans")->quantity - 24.0) < 1e-6);
    assert(std::fabs(inv.search("Fresh Milk")->quantity - 700.0) < 1e-6);
    assert(std::fabs(inv.search("Cocoa Powder")->quantity - 55.0) < 1e-6);

    // 5. Place Unpaid single-item order via placeOrder (1 Cappuccino = 4.50, 10% tax = 0.45, total = 4.95)
    CafeService::placeOrder(orders, menu, baristas, inv, 202, "Omar", "Cappuccino", 1,
                            OrderStatus::Pending, InsertLocation::End, 1,
                            10.0, PaymentMethod::Card, PaymentStatus::Unpaid, 0.0);
    const OrderNode* o202 = orders.search(202);
    assert(o202 != nullptr);
    assert(std::fabs(o202->subtotal - 4.50) < 1e-6);
    assert(std::fabs(o202->taxAmount - 0.45) < 1e-6);
    assert(std::fabs(o202->amount - 4.95) < 1e-6);
    assert(o202->paymentStatus == PaymentStatus::Unpaid);
    assert(std::fabs(inv.search("Coffee Beans")->quantity - 6.0) < 1e-6);
    assert(std::fabs(inv.search("Fresh Milk")->quantity - 550.0) < 1e-6);

    // Settle payment: underpaid rejected, exact Card accepted
    expectError([&] {
        CafeService::settlePayment(orders, 202, PaymentMethod::Card, 4.00);
    }, "settlePayment rejects underpayment");
    CafeService::settlePayment(orders, 202, PaymentMethod::Card, 4.95);
    assert(orders.search(202)->paymentStatus == PaymentStatus::Paid);
    assert(orders.search(202)->paymentMethod == PaymentMethod::Card);
    assert(std::fabs(orders.search(202)->changeAmount - 0.0) < 1e-6);

    // 6. V3 persistence round-trip including taxRate, ORDER_ITEM lines, billing & payment
    const std::string v3File = "cafenoir_test_v3.cn";
    std::remove(v3File.c_str());
    Storage::save(v3File, orders, menu, baristas, inv, cats, 10.0);

    OrderList oLoaded; MenuList mLoaded; BaristaList bLoaded;
    InventoryList iLoaded; CategoryList cLoaded;
    double loadedTax = 0.0;
    Storage::load(v3File, oLoaded, mLoaded, bLoaded, iLoaded, cLoaded, loadedTax);
    assert(std::fabs(loadedTax - 10.0) < 1e-6);
    const OrderNode* l201 = oLoaded.search(201);
    assert(l201 != nullptr);
    assert(l201->items.lineCount() == 3);
    assert(std::fabs(l201->subtotal - 20.00) < 1e-6);
    assert(std::fabs(l201->taxAmount - 2.00) < 1e-6);
    assert(std::fabs(l201->amount - 22.00) < 1e-6);
    assert(l201->paymentMethod == PaymentMethod::Cash);
    assert(l201->paymentStatus == PaymentStatus::Paid);
    assert(std::fabs(l201->amountPaid - 30.00) < 1e-6);
    assert(std::fabs(l201->changeAmount - 8.00) < 1e-6);
    assert(l201->invoiceNumber == "INV-000201");

    // Cancelling loaded multi-item order restores all 3 ingredients across all cart items once
    CafeService::changeOrderStatus(oLoaded, mLoaded, iLoaded, 201, OrderStatus::Cancelled);
    assert(!oLoaded.search(201)->stockDeducted);
    assert(std::fabs(iLoaded.search("Coffee Beans")->quantity - 82.0) < 1e-6); // 6 + 36 + 40
    assert(std::fabs(iLoaded.search("Fresh Milk")->quantity - 850.0) < 1e-6);  // 550 + 300
    assert(std::fabs(iLoaded.search("Cocoa Powder")->quantity - 80.0) < 1e-6); // 55 + 25

    // Deleting already-cancelled order does not restore again
    CafeService::deleteOrderById(oLoaded, iLoaded, 201);
    assert(std::fabs(iLoaded.search("Coffee Beans")->quantity - 82.0) < 1e-6);

    // Deleting active order 202 restores remaining 18g beans and 150ml milk -> full 100g & 1000ml
    CafeService::deleteOrderById(oLoaded, iLoaded, 202);
    assert(std::fabs(iLoaded.search("Coffee Beans")->quantity - 100.0) < 1e-6);
    assert(std::fabs(iLoaded.search("Fresh Milk")->quantity - 1000.0) < 1e-6);

    std::remove(v3File.c_str());
}

static void testPhase4AnalyticsAndReports() {
    // 1) ProductSaleList manual linked list & sorting
    ProductSaleList pList;
    assert(pList.count() == 0);
    pList.addOrAggregate("Latte", "Coffee", 5, 1750.0, 50.0, true);
    pList.addOrAggregate("Espresso", "Coffee", 12, 3000.0, 27.0, true);
    pList.addOrAggregate("Brownie", "Desserts", 3, 870.0, 40.0, true);
    pList.addOrAggregate("latte", "Coffee", 2, 700.0, 50.0, true); // case-insensitive aggregation
    assert(pList.count() == 3);

    // Verify aggregation: Latte has 5 + 2 = 7 quantity, 1750 + 700 = 2450 revenue
    pList.sortByQuantityDesc();
    const ProductSaleNode* firstNode = nullptr;
    pList.traverse([&](const ProductSaleNode& node) {
        if (!firstNode) firstNode = &node;
    });
    assert(firstNode != nullptr);
    assert(firstNode->name == "Espresso"); // 12 sold
    assert(firstNode->quantitySold == 12);

    pList.sortByRevenueDesc();
    firstNode = nullptr;
    pList.traverse([&](const ProductSaleNode& node) {
        if (!firstNode) firstNode = &node;
    });
    assert(firstNode != nullptr);
    assert(firstNode->name == "Espresso"); // 3000 revenue > 2450

    // 2) CategorySaleList manual linked list & sorting
    CategorySaleList cList;
    cList.addOrAggregate("Coffee", 10, 3500.0);
    cList.addOrAggregate("Desserts", 4, 1200.0);
    cList.addOrAggregate("coffee", 5, 1500.0); // aggregate
    assert(cList.count() == 2);
    cList.sortByRevenueDesc();
    int cCount = 0;
    cList.traverse([&](const CategorySaleNode& c) {
        if (cCount == 0) {
            assert(c.name == "Coffee");
            assert(c.itemsSold == 15);
            assert(std::fabs(c.totalRevenue - 5000.0) < 1e-4);
        }
        ++cCount;
    });

    // 3) IngredientUsageList manual linked list & sorting
    IngredientUsageList uList;
    uList.addOrAggregate("Coffee Beans", "g", 1500, 300, 100, 1.50);
    uList.addOrAggregate("Fresh Milk", "ml", 4000, 800, 500, 0.20);
    uList.addOrAggregate("coffee beans", "g", 1400, 300, 50, 1.50); // aggregate
    assert(uList.count() == 2);
    uList.sortByConsumedDesc();
    int uCount = 0;
    uList.traverse([&](const IngredientUsageNode& u) {
        if (uCount == 0) {
            assert(u.name == "Fresh Milk");
            assert(std::fabs(u.totalConsumed - 500.0) < 1e-4);
        } else if (uCount == 1) {
            assert(u.name == "Coffee Beans");
            assert(std::fabs(u.totalConsumed - 150.0) < 1e-4);
            assert(std::fabs(u.totalUsageCost - 225.0) < 1e-4);
        }
        ++uCount;
    });

    // 4) BaristaPerformanceList manual linked list
    BaristaPerformanceList bList;
    bList.recordOrder("Ali", "08:00", "16:00", true, true, false, 750.0);
    bList.recordOrder("Sara", "16:00", "24:00", false, true, false, 1200.0);
    bList.recordOrder("Ali", "08:00", "16:00", true, false, true, 0.0); // cancelled
    assert(bList.count() == 2);
    bList.sortBySalesDesc();
    int bCount = 0;
    bList.traverse([&](const BaristaPerformanceNode& b) {
        if (bCount == 0) {
            assert(b.name == "Sara");
            assert(b.servedOrders == 1);
            assert(std::fabs(b.totalSales - 1200.0) < 1e-4);
        } else if (bCount == 1) {
            assert(b.name == "Ali");
            assert(b.totalOrders == 2);
            assert(b.servedOrders == 1);
            assert(b.cancelledOrders == 1);
            assert(std::fabs(b.totalSales - 750.0) < 1e-4);
        }
        ++bCount;
    });

    // 5) Recipe Cost & Profit Calculation
    MenuList menu;
    menu.insertEnd("Cappuccino", 380, "", "Coffee");
    menu.setRecipeItem("Cappuccino", "Coffee Beans", 18); // 18 * 1.50 = 27
    menu.setRecipeItem("Cappuccino", "Fresh Milk", 150);  // 150 * 0.20 = 30 -> total unit cost = 57.0

    menu.insertEnd("Green Tea", 200, "", "Tea");
    menu.setRecipeItem("Green Tea", "Tea Leaves", 10);    // cost unknown (Tea Leaves cost = 0.0)

    InventoryList inv;
    inv.insertEnd("Coffee Beans", 1000, "g", 200, 1.50);
    inv.insertEnd("Fresh Milk", 3000, "ml", 500, 0.20);
    inv.insertEnd("Tea Leaves", 500, "g", 100, 0.0); // 0 cost

    double capCost = 0.0;
    bool capCostKnown = Analytics::calculateRecipeCost(menu, inv, "Cappuccino", capCost);
    assert(capCostKnown);
    assert(std::fabs(capCost - 57.0) < 1e-4);

    double teaCost = 0.0;
    bool teaCostKnown = Analytics::calculateRecipeCost(menu, inv, "Green Tea", teaCost);
    assert(!teaCostKnown); // missing ingredient cost

    // 6) End-to-End Analytics computation
    OrderList orders;
    std::time_t now = std::time(nullptr);

    // Order 301: Paid Cappuccino (Served) -> 380 + tax
    orders.insertEnd(301, "Zain", "Cappuccino", "Ali", OrderStatus::Served, 399.0, now - 3600, 1);
    orders.setBilling(301, 380.0, 5.0, 19.0, 399.0);
    orders.setPayment(301, PaymentMethod::Cash, PaymentStatus::Paid, 500.0, 101.0);
    orders.setInvoiceNumber(301, "INV-301");

    // Order 302: Paid Cappuccino (Served) with Card
    orders.insertEnd(302, "Sara", "Cappuccino", "Sara", OrderStatus::Served, 399.0, now - 1800, 1);
    orders.setBilling(302, 380.0, 5.0, 19.0, 399.0);
    orders.setPayment(302, PaymentMethod::Card, PaymentStatus::Paid, 399.0, 0.0);
    orders.setInvoiceNumber(302, "INV-302");

    // Order 303: Unpaid Green Tea (Pending)
    orders.insertEnd(303, "Omer", "Green Tea", "Ali", OrderStatus::Pending, 210.0, now - 900, 1);
    orders.setBilling(303, 200.0, 5.0, 10.0, 210.0);
    orders.setPayment(303, PaymentMethod::Cash, PaymentStatus::Unpaid, 0.0, 0.0);

    // Order 304: Cancelled Cappuccino
    orders.insertEnd(304, "Hina", "Cappuccino", "Ali", OrderStatus::Cancelled, 399.0, now - 600, 1);
    orders.setBilling(304, 380.0, 5.0, 19.0, 399.0);
    orders.setPayment(304, PaymentMethod::Cash, PaymentStatus::Paid, 399.0, 0.0);

    DateFilter allFilter = DateFilter::makeAllTime();
    SalesSummary s = Analytics::computeSalesSummary(orders, menu, inv, allFilter);
    assert(s.totalOrders == 4);
    assert(s.completedOrders == 2);
    assert(s.cancelledOrders == 1);
    assert(s.inProgressOrders == 1);
    assert(s.paidOrdersCount == 2);   // cancelled order does NOT count in paid revenue
    assert(s.unpaidOrdersCount == 1); // Order 303
    assert(std::fabs(s.totalPaidRevenue - 798.0) < 1e-4);
    assert(std::fabs(s.totalPaidSubtotal - 760.0) < 1e-4);
    assert(std::fabs(s.totalPaidTax - 38.0) < 1e-4);
    assert(std::fabs(s.totalUnpaidAmount - 210.0) < 1e-4);
    assert(s.cashOrdersCount == 1);
    assert(std::fabs(s.cashPaidAmount - 399.0) < 1e-4);
    assert(s.cardOrdersCount == 1);
    assert(std::fabs(s.cardPaidAmount - 399.0) < 1e-4);

    // COGS: 2 Cappuccinos sold in paid served orders: 2 * 57 = 114
    assert(std::fabs(s.totalCostOfGoodsSold - 114.0) < 1e-4);
    // Estimated Gross Profit = Subtotal (760) - COGS (114) = 646.0
    assert(std::fabs(s.estimatedGrossProfit - 646.0) < 1e-4);

    // CSV generation test
    std::string csvSummary = Analytics::exportSalesSummaryCsv(s, allFilter);
    assert(csvSummary.find("Total Orders,4") != std::string::npos);
    assert(csvSummary.find("Completed (Served) Orders,2") != std::string::npos);
    assert(csvSummary.find("Total Collected Revenue (Rs),798.00") != std::string::npos);

    // 7) Storage persistence of costPerUnit and RestockLogList
    inv.restockLogs().addLog("Coffee Beans", 500, now - 7200);
    inv.restockLogs().addLog("Fresh Milk", 1000, now - 3600);
    assert(inv.restockLogs().count() == 2);

    const std::string testFile = "test_phase4_data.cn";
    CategoryList cats;
    cats.seedDefaults();
    BaristaList baristas;
    baristas.insertEnd("Ali", "08:00", "16:00");
    baristas.insertEnd("Sara", "16:00", "00:00");

    Storage::save(testFile, orders, menu, baristas, inv, cats, 5.0);

    OrderList oLoad;
    MenuList mLoad;
    BaristaList bLoad;
    InventoryList iLoad;
    CategoryList cLoad;
    double taxLoad = 0.0;
    Storage::load(testFile, oLoad, mLoad, bLoad, iLoad, cLoad, taxLoad);

    assert(iLoad.count() == 3);
    assert(std::fabs(iLoad.search("Coffee Beans")->costPerUnit - 1.50) < 1e-6);
    assert(std::fabs(iLoad.search("Fresh Milk")->costPerUnit - 0.20) < 1e-6);
    assert(iLoad.restockLogs().count() == 2);

    int logCount = 0;
    iLoad.restockLogs().traverse([&](const RestockNode& r) {
        if (logCount == 0) {
            assert(r.ingredient == "Coffee Beans");
            assert(std::fabs(r.amountAdded - 500.0) < 1e-6);
        } else if (logCount == 1) {
            assert(r.ingredient == "Fresh Milk");
            assert(std::fabs(r.amountAdded - 1000.0) < 1e-6);
        }
        ++logCount;
    });

    std::remove(testFile.c_str());

    // 8) Ingredient Consumption across Pending + Served orders & DateFilter
    IngredientUsageList usageAll;
    Analytics::computeIngredientUsage(oLoad, iLoad, mLoad, allFilter, usageAll);
    // Orders in oLoad:
    //   301 (Served, Cappuccino x1) -> 18g beans, 150ml milk
    //   302 (Served, Cappuccino x1) -> 18g beans, 150ml milk
    //   303 (Pending, Green Tea x1) -> 10g tea leaves
    //   304 (Cancelled)             -> 0 (excluded)
    double beansUsed = 0.0, milkUsed = 0.0, teaUsed = 0.0;
    usageAll.traverse([&](const IngredientUsageNode& u) {
        if (u.name == "Coffee Beans") beansUsed = u.totalConsumed;
        if (u.name == "Fresh Milk")   milkUsed  = u.totalConsumed;
        if (u.name == "Tea Leaves")   teaUsed   = u.totalConsumed;
    });
    assert(std::fabs(beansUsed - 36.0) < 1e-6);
    assert(std::fabs(milkUsed - 300.0) < 1e-6);
    assert(std::fabs(teaUsed - 10.0) < 1e-6);

    // Date filter excluding older orders (e.g. custom range [now - 2000, now])
    // Only 302 (now - 1800) and 303 (now - 900) match! (304 is cancelled)
    DateFilter recentFilter = DateFilter::makeCustom(now - 2000, now);
    IngredientUsageList usageRecent;
    Analytics::computeIngredientUsage(oLoad, iLoad, mLoad, recentFilter, usageRecent);
    double beansRecent = 0.0;
    usageRecent.traverse([&](const IngredientUsageNode& u) {
        if (u.name == "Coffee Beans") beansRecent = u.totalConsumed;
    });
    assert(std::fabs(beansRecent - 18.0) < 1e-6);
}

static void testInsertAndDeleteAtPosition() {
    // 1) OrderList::deleteAt + CafeService::deleteOrderAt
    OrderList orders;
    expectError([&] { orders.deleteAt(1); }, "deleteAt on empty OrderList");
    orders.insertEnd(1, "A", "Latte", "Ali");
    orders.insertEnd(2, "B", "Latte", "Ali");
    orders.insertEnd(3, "C", "Latte", "Ali");
    expectError([&] { orders.deleteAt(0); }, "pos 0");
    expectError([&] { orders.deleteAt(4); }, "pos > size");
    OrderRecord mid = orders.deleteAt(2);
    assert(mid.orderId == 2);
    assert(orders.count() == 2);
    assert(orders.at(1)->orderId == 1 && orders.at(2)->orderId == 3);
    assert(orders.deleteAt(2).orderId == 3); // delete tail
    assert(orders.deleteAt(1).orderId == 1); // delete single remaining
    assert(orders.isEmpty() && orders.front() == nullptr && orders.back() == nullptr);

    // CafeService::deleteOrderAt restores stock for order at position 2
    MenuList m;
    m.insertEnd("Latte", 350, "", "Coffee");
    m.setRecipeItem("Latte", "Beans", 20);
    InventoryList inv;
    inv.insertEnd("Beans", 100, "g", 10);
    BaristaList b;
    b.insertEnd("Ali");
    CafeService::placeOrder(orders, m, b, inv, 10, "C1", "Latte", 1, OrderStatus::Pending, InsertLocation::End);
    CafeService::placeOrder(orders, m, b, inv, 20, "C2", "Latte", 2, OrderStatus::Pending, InsertLocation::End);
    assert(std::fabs(inv.search("Beans")->quantity - 40.0) < 1e-6);
    OrderRecord del = CafeService::deleteOrderAt(orders, inv, 2);
    assert(del.orderId == 20);
    assert(std::fabs(inv.search("Beans")->quantity - 80.0) < 1e-6);

    // 2) MenuList::deleteAt
    MenuList menu;
    expectError([&] { menu.deleteAt(1); }, "deleteAt on empty MenuList");
    menu.insertEnd("Espresso", 200);
    menu.insertEnd("Latte", 300);
    menu.insertEnd("Mocha", 350);
    expectError([&] { menu.deleteAt(0); }, "menu pos 0");
    expectError([&] { menu.deleteAt(4); }, "menu pos 4");
    assert(menu.deleteAt(2).name == "Latte");
    assert(menu.count() == 2);
    assert(menu.deleteAt(2).name == "Mocha");
    assert(menu.deleteAt(1).name == "Espresso");
    assert(menu.isEmpty());

    // 3) InventoryList::deleteAt
    InventoryList inv2;
    expectError([&] { inv2.deleteAt(1); }, "deleteAt on empty InventoryList");
    inv2.insertEnd("Milk", 100, "ml", 10);
    inv2.insertEnd("Sugar", 100, "g", 10);
    inv2.insertEnd("Cocoa", 100, "g", 10);
    expectError([&] { inv2.deleteAt(0); }, "inv pos 0");
    expectError([&] { inv2.deleteAt(4); }, "inv pos 4");
    assert(inv2.deleteAt(2).name == "Sugar");
    assert(inv2.deleteAt(2).name == "Cocoa");
    assert(inv2.deleteAt(1).name == "Milk");
    assert(inv2.isEmpty());

    // 4) BaristaList::insertAt and BaristaList::deleteAt (circular singly linked list)
    BaristaList baristas;
    expectError([&] { baristas.deleteAt(1); }, "deleteAt on empty BaristaList");
    expectError([&] { baristas.insertAt(2, "Ali"); }, "insertAt 2 on empty");
    baristas.insertAt(1, "Ali");     // [Ali]
    baristas.insertAt(2, "Zara");    // [Ali, Zara]
    baristas.insertAt(2, "Bilal");   // [Ali, Bilal, Zara]
    baristas.insertAt(1, "Hamza");   // [Hamza, Ali, Bilal, Zara]
    assert(baristas.count() == 4);
    assert(baristas.positionOf("Hamza") == 1);
    assert(baristas.positionOf("Ali")   == 2);
    assert(baristas.positionOf("Bilal") == 3);
    assert(baristas.positionOf("Zara")  == 4);

    // Duty rotation integrity check
    baristas.setDuty("Bilal");
    assert(baristas.deleteAt(3) == "Bilal"); // duty should pass to Zara
    assert(baristas.duty() != nullptr && baristas.duty()->name == "Zara");
    assert(baristas.deleteAt(3) == "Zara");  // delete tail -> duty wraps to Hamza
    assert(baristas.duty() != nullptr && baristas.duty()->name == "Hamza");
    assert(baristas.deleteAt(1) == "Hamza"); // delete head -> duty passes to Ali
    assert(baristas.duty() != nullptr && baristas.duty()->name == "Ali");
    assert(baristas.deleteAt(1) == "Ali");   // delete single remaining
    assert(baristas.isEmpty() && baristas.duty() == nullptr);
}

int main() {
    testLeakDetectorItself();
    expectNoLeak("OrderList",   testOrders);       std::cout << "[ok] OrderList (singly)      - no leaks\n";
    expectNoLeak("MenuList",    testMenu);         std::cout << "[ok] MenuList (doubly)       - no leaks\n";
    expectNoLeak("BaristaList", testBaristas);     std::cout << "[ok] BaristaList (circular)  - no leaks\n";
    expectNoLeak("integration", testIntegration);  std::cout << "[ok] validate-then-assign    - no leaks\n";
    expectNoLeak("stress",      testStress);       std::cout << "[ok] randomised stress test  - no leaks\n";
    expectNoLeak("analytics",   testAnalyticsFields); std::cout << "[ok] amount/date/image fields - no leaks\n";
    expectNoLeak("persistence", testPersistenceAndHelpers); std::cout << "[ok] persistence & helpers   - no leaks\n";
    expectNoLeak("phase2",      testPhase2Features); std::cout << "[ok] phase 2 inv/recipe/shift - no leaks\n";
    expectNoLeak("phase3",      testPhase3BillingAndCart); std::cout << "[ok] phase 3 billing & cart  - no leaks\n";
    expectNoLeak("phase4",      testPhase4AnalyticsAndReports); std::cout << "[ok] phase 4 analytics/reports - no leaks\n";
    expectNoLeak("posOps",      testInsertAndDeleteAtPosition); std::cout << "[ok] insertAt / deleteAt ops - no leaks\n";
    std::cout << "ALL TESTS PASSED\n";
    return 0;
}
