# arrCPROPEP Win32 GUI preview

This isolated frontend prototype follows the main window arrangement of arrCEA's `src/gui.cpp`. It does not replace the existing Python desktop or execute a solver. Controls for computation, file handling and sweeps are disabled. The O/F Ratio Sweep caption is a visual change only.

The species picker supports case-insensitive substring search, dropdown selection, and an editable amount field with a local display-only list. It loads material names from the repository's `data/propellant.dat` at startup, searching the working directory and executable directory ancestors. Set the Material database field to another compatible ASCII catalog and click Reload. Comment lines are skipped and continuation lines are joined. The dropdown is display-only; no solver identifiers or calculation parameters are generated. No physical calculation, input deck generation, or automated batch execution is included.

## Build on Windows

From the repository root, with a C++17-capable Windows compiler and CMake:

```powershell
cmake -S gui/win32_preview -B build/gui_preview
cmake --build build/gui_preview --config Release
```

Run `build/gui_preview/Release/arrCPROPEP_frontend_preview.exe` for a multi-config generator, or `build/gui_preview/arrCPROPEP_frontend_preview.exe` for a single-config generator. The preview does not modify the existing build configuration or solver.

## Manual checks

- Type a material name in either letter case in the search field: matching catalog entries appear (use a name present in your database).
- Type an unmatched string: the dropdown is empty and Add selection does nothing.
- Clear the search: all loaded entries return.
- Choose an entry, enter a display amount and click Add selection: the list updates. Clear empties it.
- Verify the application title and the O/F Ratio Sweep button caption.

Windows compilation and interactive checks have not been performed in this delivery.

## Catalog parser tests

The parser is independent of Win32. Compile and run its fixture test with a C++17 compiler:

```sh
c++ -std=c++17 gui/win32_preview/catalog_test.cpp -o catalog_test
./catalog_test data/propellant.dat
```

The current source catalog contains 1,052 material records and 40 continuation lines. The count was checked from the repository data; native C++ execution and Windows UI verification remain pending. Reload failures clear the list and show an error in the status area.
