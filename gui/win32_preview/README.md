# arrCPROPEP Win32 GUI preview

Two rows (Fuel and Oxidizer) with five editable dropdowns each, with a separate editable mass field in grams underneath each dropdown. The mass fields accept text (including decimals) for UI preview only and do not generate solver inputs. Clear selections and Reload reset the mass fields as well. All ten independently filter material names by case-insensitive substring as text is entered. The catalog is read from `data/propellant.dat` or the selected compatible ASCII file. Reload clears selections; failure clears the catalog and reports an error. No solver is connected. The O/F Ratio Sweep button opens an independent settings window; execution remains disabled.

## Windows

From the repository root, double-click `Build_GUI.bat`, then `Launch_GUI_Preview.bat`. CMake, g++ and mingw32-make are required. If the old generator cache causes errors, remove only `build/gui_preview`.

## Manual checks

- All ten fields start empty. Open any dropdown to see the catalog.
- Type a substring of a catalog name: only matching entries should appear. Clear the query to restore the list.
- Select an item and enter a decimal mass in its corresponding field; confirm the other nine material/mass pairs remain unchanged.
- Clear selections and verify all ten material and mass fields are empty.
- Reload a valid or invalid catalog and verify the status.

Windows compilation and interactive tests have not been performed.

## Catalog parser tests

The parser is independent of Win32. Compile and run its fixture test with a C++17 compiler:

```sh
c++ -std=c++17 gui/win32_preview/catalog_test.cpp -o catalog_test
./catalog_test data/propellant.dat
```

The current source catalog contains 1,052 material records and 40 continuation lines. The count was checked from the repository data; native C++ execution and Windows UI verification remain pending. Reload failures clear the list and show an error in the status area.

## Sweep window (frontend only)

Choose Linear Sweep or Custom Values, enter values, and click Check to validate the format. No input cases are generated and no calculation is performed. Import CSV loads an external UTF-8 CSV with a header (up to 16 MiB, 10,000 data rows and 64 columns). Export CSV saves the imported table. Choose numeric X and Y columns and click Plot Results to draw imported data. Run Sweep, Cancel and the progress indicator remain inactive because no solver is connected. Windows testing remains pending.
