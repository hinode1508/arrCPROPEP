# arrCPROPEP — Native GUI preview

## Windows quick start

1. Install CMake and MinGW-w64 with g++ and mingw32-make on PATH (MSYS2 UCRT64 is supported).
2. Double-click `Build_GUI.bat`.
3. Double-click `Launch_GUI_Preview.bat`.

The new GUI is a standalone catalog and mass-entry interface preview, not a solver-integrated application. It has two rows of five independently searchable material dropdowns, each paired with an editable mass field in grams (display/input only), and loads names from `data/propellant.dat`. Type directly into a dropdown to filter case-insensitively; Reload loads the specified catalog again. Operating conditions and main-window results remain placeholders. O/F Ratio Sweep opens an input-format checker and external CSV table/plot viewer; solver execution is disabled.

See [native GUI notes](gui/win32_preview/README.md). Generated build files are ignored. The existing solver and legacy desktop are retained; their original instructions follow.

---

# CPROPEP Batch Desktop v0.3

在 v0.2 原生 C 求解器與 CLI 上新增 Tkinter 桌面前端。核心、資料庫與原生 CSV schema 未修改，授權保留 GPLv2。原版 CLI 和 batch CLI 均保留。詳細求解器定義、資料庫格式、數值限制請見 `README_v0.2.md`。

## Windows 快速開始

1. 解壓縮整個 ZIP，保留資料夾結構。
2. 確認已安裝 Python 3（含 Tkinter）、CMake、MinGW-w64 GCC 與 mingw32-make，且工具在 PATH。可用 `py -3 -m tkinter` 檢查 GUI。
3. 雙擊 `Build_Windows.bat`。建置成功後，應產生 `build/bin/cpropep.exe` 和 `build/bin/cpropep_batch.exe`。
4. 雙擊 `Launch_GUI.bat`。若已有 v0.2 執行檔，可直接指定其路徑而無須重編譯。
5. Setup 頁確認 solver、兩個資料庫與輸出資料夾。Cases 頁按 Import CSV，載入現有七欄 CSV，然後 Run batch。

不需 pip 安裝第三方套件。本 ZIP 不含 Windows 預編譯 EXE；上述 Windows 步驟尚未在 Windows 實機驗證。

## Linux

安裝 GCC、CMake、Python 3 及 Tkinter（例如 Debian/Ubuntu 的 python3-tk）。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
python3 gui/batch_gui.py
```

GUI 需要桌面顯示環境。CLI 可在無桌面環境直接運行。

## Desktop workflow

- **01 Setup** — 選擇執行檔、thermo.dat、propellant.dat 與輸出根目錄。
- **02 Cases** — 匯入既有 CSV、預覽、編輯所選案例、另存 CSV。匯入會檢查表頭、欄數、case ID 唯一性與字元格式。物理參數的合法性仍由 C 核心檢查。
- **03 Matrix template** — 讀取或修改 JSON 模板，展開明確列出的變數之笛卡兒積，生成相容 CSV 案例。模板沿用 v0.2 `examples/grid.json` 格式；不會推導材料配方或推薦最優參數。最多自動生成 100,000 列。
- **04 Results** — 切換 results.csv、species.csv、diagnostics.log、process.log，或開啟過往執行資料夾。表格最多預覽 5,000 列，文字最多預覽 250,000 字元，原始檔不截斷。
- **Run batch** — 在獨立子程序執行，GUI 不需等待鎖死；每次建立唯一執行資料夾，保留案例輸入及 `run.json` 命令紀錄。
- **Cancel** — 終止子程序；中止的輸出可能不完整，不應視為完整計算。進度條表示運行中而非精確完成百分比。

輸出：每次執行使用 `runs/run_YYYYMMDD_HHMMSS_ffffff/`，保留 `cases.csv`, `results.csv`, `species.csv`, `diagnostics.log`, `process.log`, `run.json`。可用 Excel 直接開啟 CSV。`CHECK_LOG` 或非零退出代碼必須查閱診斷訊息。

## CSV 相容性

```csv
case_id,mode,pressure_atm,temperature_K,exit_type,exit_value,components
```

原有 v0.2 格式無須轉換。參考溫度、壓力及物種分率的物理定義和限制均沿用 v0.2。此版本沒有額外添加配方濃度換算、材料名稱下拉選單、圖表、Excel xlsx 原生匯出或多核心運算。

## Validation

Linux GCC / CMake, Python 3.13, Tkinter under Xvfb：

```sh
python3 tests/test_batch.py build/bin/cpropep_batch build/bin/cpropep
xvfb-run -a python3 tests/test_gui.py build/bin/cpropep_batch
```

原版四種模式及 GUI 整合測試通過（詳見 `validation/v0.3_test_summary.txt`）。GUI 測試使用上游資料庫和原有示例，未對其他使用者案例進行計算或獨立數值驗證。未驗證 Windows 實機、取消長時間工作、大型批次效能及第三方求解器數值一致性。
