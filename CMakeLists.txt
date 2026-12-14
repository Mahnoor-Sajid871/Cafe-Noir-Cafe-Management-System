cmake_minimum_required(VERSION 3.16)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Choose the type of build (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()
project(CafeNoir VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TESTS        "Build the console tests (no Qt needed)"              ON)
option(ENABLE_SANITIZERS  "Build with AddressSanitizer + UBSan (GCC/Clang)"     OFF)

if(ENABLE_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=address,undefined)
endif()

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# ---------------------------------------------------------------------------
# 1) Pure C++ data structures (NO Qt)
# ---------------------------------------------------------------------------
add_library(cafe_ds STATIC
    src/datastructures/DSError.h
    src/datastructures/StringUtil.h
    src/datastructures/OrderList.h     src/datastructures/OrderList.cpp
    src/datastructures/MenuList.h      src/datastructures/MenuList.cpp
    src/datastructures/BaristaList.h   src/datastructures/BaristaList.cpp
    src/datastructures/InventoryList.h src/datastructures/InventoryList.cpp
    src/datastructures/CategoryList.h  src/datastructures/CategoryList.cpp
    src/datastructures/CafeService.h   src/datastructures/CafeService.cpp
    src/datastructures/Storage.h       src/datastructures/Storage.cpp
    src/datastructures/Analytics.h     src/datastructures/Analytics.cpp
)
target_include_directories(cafe_ds PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# ---------------------------------------------------------------------------
# 2) Console tests
# ---------------------------------------------------------------------------
if(BUILD_TESTS)
    enable_testing()
    add_executable(test_datastructures tests/test_datastructures.cpp)
    target_link_libraries(test_datastructures PRIVATE cafe_ds)
    add_test(NAME datastructures COMMAND test_datastructures)
endif()

# ---------------------------------------------------------------------------
# 3) Qt GUI (Qt 6 preferred, Qt 5 also works)
# ---------------------------------------------------------------------------
find_package(Qt6 COMPONENTS Widgets PrintSupport QUIET)
if(Qt6_FOUND)
    set(CAFE_QT_MAJOR 6)
else()
    find_package(Qt5 COMPONENTS Widgets PrintSupport QUIET)
    if(Qt5_FOUND)
        set(CAFE_QT_MAJOR 5)
    endif()
endif()

if(CAFE_QT_MAJOR)
    message(STATUS "Building the GUI with Qt ${CAFE_QT_MAJOR}")
    set(CMAKE_AUTOMOC ON)

    add_executable(CafeNoir
        src/main.cpp
        src/gui/AppPaths.h
        src/gui/GuiCommon.h
        src/gui/ChartWidget.h   src/gui/ChartWidget.cpp
        src/gui/BannerWidget.h  src/gui/BannerWidget.cpp
        src/gui/LoginDialog.h   src/gui/LoginDialog.cpp
        src/gui/InvoiceDialog.h src/gui/InvoiceDialog.cpp
        src/gui/MainWindow.h    src/gui/MainWindow.cpp
        src/gui/DashboardTab.h  src/gui/DashboardTab.cpp
        src/gui/OrdersTab.h     src/gui/OrdersTab.cpp
        src/gui/BillingTab.h    src/gui/BillingTab.cpp
        src/gui/MenuTab.h       src/gui/MenuTab.cpp
        src/gui/InventoryTab.h  src/gui/InventoryTab.cpp
        src/gui/BaristaTab.h    src/gui/BaristaTab.cpp
        src/gui/ReportsTab.h    src/gui/ReportsTab.cpp
    )
    target_include_directories(CafeNoir PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(CafeNoir PRIVATE CAFENOIR_SOURCE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    target_link_libraries(CafeNoir PRIVATE Qt${CAFE_QT_MAJOR}::Widgets Qt${CAFE_QT_MAJOR}::PrintSupport cafe_ds)
    set_target_properties(CafeNoir PROPERTIES
        WIN32_EXECUTABLE ON
        MACOSX_BUNDLE ON)

    if(BUILD_TESTS)
        add_executable(test_gui_e2e
            tests/test_gui_e2e.cpp
            src/gui/AppPaths.h
            src/gui/GuiCommon.h
            src/gui/ChartWidget.h   src/gui/ChartWidget.cpp
            src/gui/BannerWidget.h  src/gui/BannerWidget.cpp
            src/gui/LoginDialog.h   src/gui/LoginDialog.cpp
            src/gui/InvoiceDialog.h src/gui/InvoiceDialog.cpp
            src/gui/MainWindow.h    src/gui/MainWindow.cpp
            src/gui/DashboardTab.h  src/gui/DashboardTab.cpp
            src/gui/OrdersTab.h     src/gui/OrdersTab.cpp
            src/gui/BillingTab.h    src/gui/BillingTab.cpp
            src/gui/MenuTab.h       src/gui/MenuTab.cpp
            src/gui/InventoryTab.h  src/gui/InventoryTab.cpp
            src/gui/BaristaTab.h    src/gui/BaristaTab.cpp
            src/gui/ReportsTab.h    src/gui/ReportsTab.cpp
        )
        target_include_directories(test_gui_e2e PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_compile_definitions(test_gui_e2e PRIVATE CAFENOIR_SOURCE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
        target_link_libraries(test_gui_e2e PRIVATE Qt${CAFE_QT_MAJOR}::Widgets Qt${CAFE_QT_MAJOR}::PrintSupport cafe_ds)
        add_test(NAME gui_e2e COMMAND test_gui_e2e)
    endif()
else()
    message(WARNING "Qt not found - only the data structures and tests will be built. "
                    "Open the project in Qt Creator (or set CMAKE_PREFIX_PATH) to build the GUI.")
endif()
