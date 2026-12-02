# arrCPROPEP — Win32-only desktop branch

This branch retains the native CPROPEP solver and databases and uses Win32 as its only desktop frontend. The old Python/Tkinter desktop and its related scripts and generated data are excluded.

## Windows GUI

1. Install CMake and a MinGW-w64 C++ toolchain (g++ and mingw32-make).
2. Double-click `Build_Windows.bat`.
3. Double-click `Launch_GUI.bat`.

The scripts build and launch the existing standalone Win32 GUI preview. Python is not required for the GUI. The GUI provides two rows of five searchable catalog fields with gram-entry fields, database reload, and a sweep settings / external CSV viewer. The solver is not connected to the GUI. Calculation and Run Sweep remain disabled.

See [GUI documentation](gui/win32_preview/README.md) for the current limitations and checks.

## Repository layout

- `gui/win32_preview/`: native Win32 C++ desktop code and its CMake configuration.
- `apps/`, `lib/`, root `CMakeLists.txt`: existing C solver, CLI targets and native libraries, preserved unchanged.
- `data/`: both original databases, preserved unchanged.
- `examples/`, `tests/test_batch.py`, `validation/test_summary.txt`: existing solver-related fixtures and historical validation.
- `README_v0.2.md`: existing solver documentation, with obsolete standalone grid-helper instructions removed.
- `LICENSE`: original license, preserved unchanged.

The root CMake project remains independent of the GUI CMake project. See the existing solver documentation for its build instructions. Python is retained only as an optional solver regression-test dependency, not as a desktop runtime dependency.

This branch cleanup has been verified against the repository tree. Native Windows compilation and interaction tests have not been run.
