# Cafe Noir — Coffee Shop Management System

A complete C++17 & Qt Widgets desktop application for coffee shop management, built around manually implemented pointer-based linked lists (zero STL containers for core records).

## Tech Stack & Prerequisites

- **Language:** C++17
- **UI Framework:** Qt 6.12.1 (Qt Widgets & PrintSupport; Qt 5 also supported)
- **Compiler:** MinGW 64-bit (GCC 15.1.0 via Qt Tools)
- **Build System:** CMake 3.16+

## Project Structure

```text
CafeNoir/
├── CMakeLists.txt
├── README.md
├── resources/
│   └── cafenoir_icon.svg
├── src/
│   ├── main.cpp
│   ├── datastructures/   # Pure C++17 manual linked lists, service, storage, analytics
│   └── gui/              # Qt Widgets tabs, dialogs, theme & portable AppPaths
├── tests/
│   ├── test_datastructures.cpp
│   └── test_gui_e2e.cpp
└── data/                 # Auto-created portable data directory
    ├── cafenoir_data.cn  # Main database (V1/V2/V3 compatible)
    ├── backups/          # Manual & automatic backups
    ├── invoices/         # Saved customer PDF invoices
    ├── reports/          # Saved PDF business reports
    ├── exports/          # Exported CSV reports
    └── menu_images/      # Menu item thumbnails
```

## Admin Login Credentials

- **Username:** `admin`
- **Password:** `admin123`

## Building From Source (Fresh Build)

### Option 1: Qt Creator
1. Open `CMakeLists.txt` in Qt Creator.
2. Select the **Desktop Qt 6.12.1 MinGW 64-bit** kit.
3. Click **Configure Project**, then **Build & Run** (`Ctrl+R`).

### Option 2: Command Line (PowerShell)
```powershell
$env:PATH = "C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\mingw1510_64\bin;C:\Qt\6.12.1\mingw_64\bin;" + $env:PATH
cmake -S . -B build_fresh -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/mingw_64"
cmake --build build_fresh --parallel 4
```

## Running Tests

```powershell
.\build_fresh\test_datastructures.exe
.\build_fresh\test_gui_e2e.exe
```

## Data Portability & AppData Migration

- All persistent records, backups, invoices, reports, exports, and menu images are stored inside `CafeNoir/data/` (or `<ExeDir>/data/` for standalone deployments).
- On first startup, if `data/cafenoir_data.cn` does not exist and an older `%APPDATA%\Cafe Noir\cafenoir_data.cn` exists, Cafe Noir safely copies the legacy database and images into `data/` while preserving the original AppData copy untouched.
