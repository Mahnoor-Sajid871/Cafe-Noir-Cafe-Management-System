#include "Storage.h"
#include "DSError.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace cn {

namespace {

const char* kMagicHeaderV1 = "CAFENOIR_DATA_V1";
const char* kMagicHeaderV2 = "CAFENOIR_DATA_V2";
const char* kMagicHeaderV3 = "CAFENOIR_DATA_V3";

void makeDirIfMissing(const std::string& dir) {
    if (dir.empty()) return;
#ifdef _WIN32
    _mkdir(dir.c_str());
#else
    mkdir(dir.c_str(), 0755);
#endif
}

void ensureParentDirectories(const std::string& filePath) {
    for (std::size_t i = 0; i < filePath.size(); ++i) {
        if (filePath[i] == '/' || filePath[i] == '\\') {
            if (i == 0) continue;
            if (i == 2 && filePath[1] == ':') continue;
            makeDirIfMissing(filePath.substr(0, i));
        }
    }
}

bool replaceFile(const std::string& tmpPath, const std::string& targetPath, std::string& errOut) {
#ifdef _WIN32
    if (MoveFileExA(tmpPath.c_str(), targetPath.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    errOut = "Windows error " + std::to_string(GetLastError());
    std::remove(tmpPath.c_str());
    return false;
#else
    if (std::rename(tmpPath.c_str(), targetPath.c_str()) == 0) return true;
    std::remove(targetPath.c_str());
    if (std::rename(tmpPath.c_str(), targetPath.c_str()) == 0) return true;
    errOut = std::strerror(errno);
    std::remove(tmpPath.c_str());
    return false;
#endif
}

std::string escapeField(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        if (ch == '\\')      out += "\\\\";
        else if (ch == '|')  out += "\\|";
        else if (ch == '\n') out += "\\n";
        else if (ch == '\r') out += "\\r";
        else                 out += ch;
    }
    return out;
}

int splitLine(const std::string& line, std::string out[], int maxFields, int lineNo) {
    int count = 0;
    std::string cur;
    bool escaped = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (escaped) {
            if (ch == '\\')     cur += '\\';
            else if (ch == '|') cur += '|';
            else if (ch == 'n') cur += '\n';
            else if (ch == 'r') cur += '\r';
            else                cur += ch;
            escaped = false;
        } else if (ch == '\\') {
            escaped = true;
        } else if (ch == '|') {
            if (count >= maxFields)
                throw DSError("Malformed data file (too many fields on line " + std::to_string(lineNo) + ").");
            out[count++] = cur;
            cur.clear();
        } else {
            cur += ch;
        }
    }
    if (escaped)
        throw DSError("Malformed data file (dangling escape on line " + std::to_string(lineNo) + ").");
    if (count >= maxFields)
        throw DSError("Malformed data file (too many fields on line " + std::to_string(lineNo) + ").");
    out[count++] = cur;
    return count;
}

int parseIntStrict(const std::string& s, int lineNo) {
    if (s.empty()) throw DSError("Missing integer on line " + std::to_string(lineNo) + ".");
    char* end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0')
        throw DSError("Invalid integer '" + s + "' on line " + std::to_string(lineNo) + ".");
    return static_cast<int>(v);
}

long long parseLongLongStrict(const std::string& s, int lineNo) {
    if (s.empty()) throw DSError("Missing timestamp on line " + std::to_string(lineNo) + ".");
    char* end = nullptr;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0')
        throw DSError("Invalid timestamp '" + s + "' on line " + std::to_string(lineNo) + ".");
    return v;
}

double parseDoubleStrict(const std::string& s, int lineNo) {
    if (s.empty()) throw DSError("Missing number on line " + std::to_string(lineNo) + ".");
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str() || *end != '\0' || !std::isfinite(v))
        throw DSError("Invalid number '" + s + "' on line " + std::to_string(lineNo) + ".");
    return v;
}

bool parseBoolStrict(const std::string& s, int lineNo) {
    if (s == "1" || s == "true")  return true;
    if (s == "0" || s == "false") return false;
    throw DSError("Invalid boolean '" + s + "' on line " + std::to_string(lineNo) + ".");
}

} // namespace

void Storage::save(const std::string&   filePath,
                   const OrderList&     orders,
                   const MenuList&      menu,
                   const BaristaList&   baristas,
                   const InventoryList& inventory,
                   const CategoryList&  categories,
                   double               taxRate) {
    if (filePath.empty())
        throw DSError("Save file path cannot be empty.");

    ensureParentDirectories(filePath);

    const std::string tmpPath = filePath + ".tmp";
    {
        std::FILE* fp = std::fopen(tmpPath.c_str(), "wb");
        if (fp == nullptr)
            throw DSError("Could not open '" + filePath + "' for writing.");

        bool writeOk = true;
        auto writeLine = [&](const std::string& line) {
            if (!writeOk) return;
            if (!line.empty() && std::fwrite(line.data(), 1, line.size(), fp) != line.size()) {
                writeOk = false;
                return;
            }
            if (std::fputc('\n', fp) == EOF) writeOk = false;
        };

        auto formatDouble = [](double v) -> std::string {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.12g", v);
            return std::string(buf);
        };

        writeLine(kMagicHeaderV3);
        writeLine("SETTING|taxRate|" + formatDouble(taxRate));

        categories.traverse([&](const CategoryNode& c) {
            writeLine("CATEGORY|" + escapeField(c.name));
        });

        inventory.traverseForward([&](const IngredientNode& ing) {
            writeLine("INVENTORY|" + escapeField(ing.name) + "|" + formatDouble(ing.quantity) + "|" +
                      escapeField(ing.unit) + "|" + formatDouble(ing.minStock) + "|" + formatDouble(ing.costPerUnit));
        });

        inventory.restockLogs().traverse([&](const RestockNode& r) {
            writeLine("RESTOCK|" + escapeField(r.ingredient) + "|" + formatDouble(r.amountAdded) + "|" +
                      std::to_string(r.timestamp));
        });

        menu.traverseForward([&](const MenuNode& m) {
            writeLine("MENU|" + escapeField(m.name) + "|" + formatDouble(m.price) + "|" +
                      escapeField(m.imagePath) + "|" + escapeField(m.category));
            menu.traverseRecipe(m.name, [&](const RecipeItemNode& r) {
                writeLine("RECIPE|" + escapeField(m.name) + "|" +
                          escapeField(r.ingredient) + "|" + formatDouble(r.amountPerUnit));
            });
        });

        baristas.traverse([&](const BaristaNode& b, bool) {
            writeLine("BARISTA|" + escapeField(b.name) + "|" +
                      escapeField(b.shiftStart) + "|" + escapeField(b.shiftEnd));
        });
        if (baristas.duty() != nullptr) {
            writeLine("DUTY|" + escapeField(baristas.duty()->name));
        }

        orders.traverse([&](const OrderNode& o) {
            writeLine("ORDER|" + std::to_string(o.orderId) + "|" + escapeField(o.customer) + "|" +
                      escapeField(o.coffee) + "|" + escapeField(o.barista) + "|" +
                      statusToString(o.status) + "|" + formatDouble(o.amount) + "|" +
                      std::to_string(static_cast<long long>(o.placedAt)) + "|" +
                      std::to_string(o.quantity) + "|" + (o.stockDeducted ? "1" : "0") + "|" +
                      formatDouble(o.subtotal) + "|" + formatDouble(o.taxRate) + "|" +
                      formatDouble(o.taxAmount) + "|" + paymentMethodToString(o.paymentMethod) + "|" +
                      paymentStatusToString(o.paymentStatus) + "|" + formatDouble(o.amountPaid) + "|" +
                      formatDouble(o.changeAmount) + "|" + escapeField(o.invoiceNumber));
            o.items.traverse([&](const OrderItemNode& item) {
                writeLine("ORDER_ITEM|" + std::to_string(o.orderId) + "|" +
                          escapeField(item.name) + "|" + std::to_string(item.quantity) + "|" +
                          formatDouble(item.unitPrice));
            });
            orders.traverseDeducted(o.orderId, [&](const DeductedItemNode& d) {
                writeLine("DEDUCTED|" + std::to_string(o.orderId) + "|" +
                          escapeField(d.ingredient) + "|" + formatDouble(d.amount));
            });
        });

        if (std::fflush(fp) != 0) writeOk = false;
        if (std::fclose(fp) != 0) writeOk = false;

        if (!writeOk) {
            std::remove(tmpPath.c_str());
            throw DSError("Failed while writing data to '" + filePath + "'.");
        }
    }

    std::string errMsg;
    if (!replaceFile(tmpPath, filePath, errMsg)) {
        throw DSError("Could not finalize saved file '" + filePath + "': " + errMsg);
    }
}

void Storage::load(const std::string& filePath,
                   OrderList&         orders,
                   MenuList&          menu,
                   BaristaList&       baristas,
                   InventoryList&     inventory,
                   CategoryList&      categories,
                   double&            taxRate) {
    if (filePath.empty())
        throw DSError("Load file path cannot be empty.");

    std::FILE* fp = std::fopen(filePath.c_str(), "rb");
    if (fp == nullptr)
        throw DSError("Could not open '" + filePath + "' for reading.");

    struct FileCloser {
        std::FILE* f;
        ~FileCloser() { if (f) std::fclose(f); }
    } closer{fp};

    auto readLine = [&](std::string& out) -> bool {
        out.clear();
        int ch = std::fgetc(fp);
        if (ch == EOF) return false;
        while (ch != EOF && ch != '\n') {
            if (ch != '\r') out += static_cast<char>(ch);
            ch = std::fgetc(fp);
        }
        return true;
    };

    std::string line;
    if (!readLine(line))
        throw DSError("Data file '" + filePath + "' is empty.");

    int version = 0;
    if (line == kMagicHeaderV1)      version = 1;
    else if (line == kMagicHeaderV2) version = 2;
    else if (line == kMagicHeaderV3) version = 3;
    else throw DSError("Invalid or unsupported Cafe Noir data file format.");

    OrderList     tmpOrders;
    MenuList      tmpMenu;
    BaristaList   tmpBaristas;
    InventoryList tmpInventory;
    CategoryList  tmpCategories;
    std::string   dutyName;
    double        tmpTaxRate = 5.0;

    // Track whether ORDER_ITEM rows have already started for a given orderId
    int currentItemsOrderId = -1;
    OrderItemList pendingItems;
    auto flushPendingItems = [&]() {
        if (currentItemsOrderId > 0 && !pendingItems.isEmpty()) {
            tmpOrders.replaceItems(currentItemsOrderId, pendingItems);
        }
        currentItemsOrderId = -1;
        pendingItems.clear();
    };

    std::string fields[20];
    int lineNo = 1;
    while (readLine(line)) {
        ++lineNo;
        if (line.empty() || line[0] == '#') continue;

        const int count = splitLine(line, fields, 20, lineNo);
        const std::string& kind = fields[0];

        if (kind == "SETTING") {
            if (count != 3)
                throw DSError("Invalid SETTING record on line " + std::to_string(lineNo) + ".");
            if (fields[1] == "taxRate") {
                const double r = parseDoubleStrict(fields[2], lineNo);
                if (r < 0.0 || r > 100.0)
                    throw DSError("Invalid taxRate on line " + std::to_string(lineNo) + ".");
                tmpTaxRate = r;
            }
        } else if (kind == "CATEGORY") {
            if (count != 2)
                throw DSError("Invalid CATEGORY record on line " + std::to_string(lineNo) + ".");
            if (tmpCategories.search(fields[1]) == nullptr)
                tmpCategories.insertEnd(fields[1]);
        } else if (kind == "INVENTORY") {
            if (count != 5 && count != 6)
                throw DSError("Invalid INVENTORY record on line " + std::to_string(lineNo) + ".");
            const double qty = parseDoubleStrict(fields[2], lineNo);
            const double minStk = parseDoubleStrict(fields[4], lineNo);
            const double cost = (count == 6) ? parseDoubleStrict(fields[5], lineNo) : 0.0;
            tmpInventory.insertEnd(fields[1], qty, fields[3], minStk, cost);
        } else if (kind == "RESTOCK") {
            if (count != 4)
                throw DSError("Invalid RESTOCK record on line " + std::to_string(lineNo) + ".");
            const double amt = parseDoubleStrict(fields[2], lineNo);
            const long long ts = parseLongLongStrict(fields[3], lineNo);
            tmpInventory.restockLogs().addLog(fields[1], amt, ts);
        } else if (kind == "MENU") {
            if (count != 4 && count != 5)
                throw DSError("Invalid MENU record on line " + std::to_string(lineNo) + ".");
            const double price = parseDoubleStrict(fields[2], lineNo);
            const std::string cat = (count == 5) ? fields[4] : "Coffee";
            tmpMenu.insertEnd(fields[1], price, fields[3], cat);
        } else if (kind == "RECIPE") {
            if (count != 4)
                throw DSError("Invalid RECIPE record on line " + std::to_string(lineNo) + ".");
            const double amt = parseDoubleStrict(fields[3], lineNo);
            tmpMenu.setRecipeItem(fields[1], fields[2], amt);
        } else if (kind == "BARISTA") {
            if (count != 2 && count != 4)
                throw DSError("Invalid BARISTA record on line " + std::to_string(lineNo) + ".");
            const std::string start = (count == 4) ? fields[2] : "08:00";
            const std::string end   = (count == 4) ? fields[3] : "22:00";
            tmpBaristas.insertEnd(fields[1], start, end);
        } else if (kind == "DUTY") {
            if (count != 2)
                throw DSError("Invalid DUTY record on line " + std::to_string(lineNo) + ".");
            dutyName = fields[1];
        } else if (kind == "ORDER") {
            flushPendingItems();
            if (count != 8 && count != 10 && count != 18)
                throw DSError("Invalid ORDER record on line " + std::to_string(lineNo) + ".");
            const int id = parseIntStrict(fields[1], lineNo);
            const OrderStatus status = statusFromString(fields[5]);
            const double amount = parseDoubleStrict(fields[6], lineNo);
            const std::time_t when = static_cast<std::time_t>(parseLongLongStrict(fields[7], lineNo));
            const int qty = (count >= 10) ? parseIntStrict(fields[8], lineNo) : 1;
            const bool deducted = (count >= 10) ? parseBoolStrict(fields[9], lineNo) : false;
            tmpOrders.insertEnd(id, fields[2], fields[3], fields[4], status, amount, when, qty, deducted);

            if (count == 18) {
                const double sub       = parseDoubleStrict(fields[10], lineNo);
                const double oTaxRate  = parseDoubleStrict(fields[11], lineNo);
                const double oTaxAmt   = parseDoubleStrict(fields[12], lineNo);
                const PaymentMethod pm = paymentMethodFromString(fields[13]);
                const PaymentStatus ps = paymentStatusFromString(fields[14]);
                const double paid      = parseDoubleStrict(fields[15], lineNo);
                const double chg       = parseDoubleStrict(fields[16], lineNo);
                tmpOrders.setBilling(id, sub, oTaxRate, oTaxAmt, amount);
                tmpOrders.setPayment(id, pm, ps, paid, chg);
                tmpOrders.setInvoiceNumber(id, fields[17]);
            }
        } else if (kind == "ORDER_ITEM") {
            if (count != 5)
                throw DSError("Invalid ORDER_ITEM record on line " + std::to_string(lineNo) + ".");
            const int id = parseIntStrict(fields[1], lineNo);
            const int qty = parseIntStrict(fields[3], lineNo);
            const double unitPrice = parseDoubleStrict(fields[4], lineNo);
            if (currentItemsOrderId != id) {
                flushPendingItems();
                currentItemsOrderId = id;
            }
            pendingItems.addItem(fields[2], qty, unitPrice);
        } else if (kind == "DEDUCTED") {
            if (count != 4)
                throw DSError("Invalid DEDUCTED record on line " + std::to_string(lineNo) + ".");
            const int id = parseIntStrict(fields[1], lineNo);
            const double amt = parseDoubleStrict(fields[3], lineNo);
            tmpOrders.addDeductedRecord(id, fields[2], amt);
        } else {
            throw DSError("Unknown record type '" + kind + "' on line " + std::to_string(lineNo) + ".");
        }
    }
    flushPendingItems();

    if (version == 1 && tmpCategories.isEmpty()) {
        tmpCategories.seedDefaults();
    }

    if (!dutyName.empty() && !tmpBaristas.isEmpty()) {
        tmpBaristas.setDuty(dutyName);
    }

    orders.swap(tmpOrders);
    menu.swap(tmpMenu);
    baristas.swap(tmpBaristas);
    inventory.swap(tmpInventory);
    categories.swap(tmpCategories);
    taxRate = tmpTaxRate;
}

void Storage::save(const std::string&   filePath,
                   const OrderList&     orders,
                   const MenuList&      menu,
                   const BaristaList&   baristas,
                   const InventoryList& inventory,
                   const CategoryList&  categories) {
    save(filePath, orders, menu, baristas, inventory, categories, 5.0);
}

void Storage::load(const std::string& filePath,
                   OrderList&         orders,
                   MenuList&          menu,
                   BaristaList&       baristas,
                   InventoryList&     inventory,
                   CategoryList&      categories) {
    double unusedTax = 5.0;
    load(filePath, orders, menu, baristas, inventory, categories, unusedTax);
}

void Storage::save(const std::string& filePath,
                   const OrderList&   orders,
                   const MenuList&    menu,
                   const BaristaList& baristas) {
    InventoryList emptyInv;
    CategoryList  emptyCats;
    save(filePath, orders, menu, baristas, emptyInv, emptyCats, 5.0);
}

void Storage::load(const std::string& filePath,
                   OrderList&         orders,
                   MenuList&          menu,
                   BaristaList&       baristas) {
    InventoryList tmpInv;
    CategoryList  tmpCats;
    double unusedTax = 5.0;
    load(filePath, orders, menu, baristas, tmpInv, tmpCats, unusedTax);
}

} // namespace cn
