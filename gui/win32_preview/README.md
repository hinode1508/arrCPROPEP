# arrCPROPEP Win32 GUI preview

This isolated frontend prototype follows the main window arrangement of arrCEA's `src/gui.cpp`. It does not replace the existing Python desktop or execute a solver. Controls for computation, file handling and sweeps are disabled. The O/F Ratio Sweep caption is a visual change only.

The species picker supports case-insensitive substring search, dropdown selection, and an editable amount field with a local display-only list. It uses six demonstration entries, not the CPROPEP database. No physical calculation, input deck generation, or automated batch execution is included.

## Build on Windows

From the repository root, with a C++17-capable Windows compiler and CMake:

```powershell
cmake -S gui/win32_preview -B build/gui_preview
cmake --build build/gui_preview --config Release
```

Run `build/gui_preview/Release/arrCPROPEP_frontend_preview.exe` for a multi-config generator, or `build/gui_preview/arrCPROPEP_frontend_preview.exe` for a single-config generator. The preview does not modify the existing build configuration or solver.

## Manual checks

- Type `argon` or `AR` in the search field: matching demonstration entries appear.
- Type an unmatched string: the dropdown is empty and Add selection does nothing.
- Clear the search: all six entries return.
- Choose an entry, enter a display amount and click Add selection: the list updates. Clear empties it.
- Verify the application title and the O/F Ratio Sweep button caption.

Windows compilation and interactive checks have not been performed in this delivery.
