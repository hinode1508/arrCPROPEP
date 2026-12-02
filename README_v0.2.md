# CPROPEP Batch v0.2 — native C frontend

Based on the user-supplied Rocket Workbench archive, upstream commit `7087cff54c9e00a3d15fcd19e80ba76aac983ee0` (2026-04-17). Upstream authors and GPLv2 license are retained. This is a standalone CPROPEP subset, not a replacement of the entire Rocket Workbench suite.

## Build

Windows: install CMake and a MinGW-w64 GCC toolchain (with `mingw32-make` on PATH). In PowerShell from the extracted directory:

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
.\build\bin\cpropep_batch.exe data\thermo.dat data\propellant.dat examples\cases.csv results.csv species.csv diagnostics.log
```

Linux (GCC, CMake):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/bin/cpropep_batch data/thermo.dat data/propellant.dat examples/cases.csv results.csv species.csv diagnostics.log
```

The original `cpropep` CLI is also built. For example, to obtain propellant IDs, run it from `data/` with `-p` (redirect to a file if desired). The batch executable takes database paths explicitly, and does not need `cpropep.conf`.

## Input CSV

Use exactly this header (UTF-8 or UTF-8 BOM, comma-separated; no quoted fields):

```
case_id,mode,pressure_atm,temperature_K,exit_type,exit_value,components
```

Each row is independent. `case_id` consists of ASCII letters, digits, period, hyphen or underscore. `components` is a semicolon-separated list of `ID:quantity:unit`, where unit is `g` or `m` (moles), quantities are positive, and IDs come from the supplied propellant database. Maximum 20 distinct ingredients. Duplicate IDs in one row are rejected. The component list is supplied by the researcher, not inferred by the program. Pressure inputs are absolute atm; temperatures are K. Decimal point is `.`. Empty fields must remain empty; zero is not a blank. Modes:

| Mode | Required conditions | Output stations |
|---|---|---|
| TP | pressure, temperature | chamber |
| HP | pressure | chamber |
| FR | pressure, exit_type, exit_value | chamber, throat, exit |
| EQ | pressure, exit_type, exit_value | chamber, throat, exit |

Exit types: `pressure_atm`, `supersonic_area_ratio`, `subsonic_area_ratio`. The latter two are dimensionless. This preserves the upstream API; tests below cover pressure-specified exits only. Do not use the same file for input and output; outputs are overwritten. Blank and comment lines beginning with `#` are ignored. CSV uses one physical line per case and has a 16 KiB line limit.

### Optional parameter table generator

Python 3 standard library only. Edit `examples/grid.json` to define explicit variable lists and the row template. The script expands their Cartesian product without invoking the solver. Braced names in the template refer to the variables. Output file must not already exist.

```sh
python tools/expand_cases.py examples/grid.json generated.csv
```

Then substitute `generated.csv` for `examples/cases.csv` in the batch command. Input conditions and composition are always specified by the user; no automatic optimization or best-case selection is performed.

## Output

- `results.csv`: long-format numeric output, one row per station per successful case (or one error row). Pressure in atm and bar, temperature in K, molar mass in g/mol, thermodynamic properties in original solver units, gamma (isentropic exponent), and applicable upstream performance fields. Performance fields are blank for TP/HP and chamber rows. Isp and Ivac are available both in m/s and s using g0=9.80665 m/s². Isp is the upstream quantity, not an independently computed sea-level thrust correction. Ivac is the upstream vacuum quantity.
- `species.csv`: one row per positive species per station, with phase, upstream species ID, name, mol/g and fraction relative to total gas + condensed molar amount at that station. This is not gas-only mole fraction. Zero species omitted. Join using `row` and `station`.
- `diagnostics.log`: solver output and case-specific diagnostics. `CHECK_LOG` means the core emitted diagnostic text, not necessarily failure. Review before using the result. `ERROR` means rejected input, negative solver return, or nonfinite/invalid selected outputs. `-100` is frontend input rejection; `-101` invalid numerical state. The process continues after ordinary row errors. Exit code 0 = no error rows (warnings possible), 1 = at least one error row, 2 = setup/I/O failure. A crash in the legacy solver is not isolated by this single-process implementation.

## Implementation and validation

`apps/cpropep/src/batch.c` calls `equilibrium`, `frozen_performance`, and `shifting_performance` directly via `libcpropep`. Databases are loaded once. Each row starts with a freshly zeroed equilibrium structure, avoiding cross-case state contamination. All upstream thermochemical equations are retained; `lib/cpropep/src/equilibrium.c` includes narrow bounds checks for element and product lists. Original CLI source is retained as supplied. Other Rocket Workbench applications are omitted.

```sh
python tests/test_batch.py build/bin/cpropep_batch build/bin/cpropep
```

For Windows, use the `.exe` paths instead. Tested using Linux GCC/CMake with the actual upstream databases: four modes, row failure recovery, repeatability, species normalization, seconds conversion, and independent legacy CLI temperature parity for TP, HP, EQ (printed precision). FR ran directly through the core but was not compared with the legacy CLI; the original CLI FR branch reinitializes the input structure. The grid generator was also tested. No independent NASA CEA/ProPEP3 numerical validation, Windows build, large-batch benchmark, or area-ratio regression was performed. The underlying legacy numerical solver can fail or produce questionable output; review diagnostics and validate against known references before research use.
