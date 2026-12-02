#!/usr/bin/env python3
"""Build and run the host tests for the firmware's control logic.

    python tools/run_tests.py

Compiles the real firmware sources under test (burn engine, fan control,
matrix text) for this computer, with small stand-ins for the Arduino API and
the board (tests/host), then runs every test in its own process so no state
leaks between tests.

Uses g++ or clang++ when found on PATH, otherwise Microsoft Visual C++ from a
Visual Studio install (found with vswhere). Exit code 0 means every test passed.
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SKETCH = ROOT / "BoilerAssistant_3_3_Total_Domination"
TESTS = ROOT / "tests"
BUILD = TESTS / ".build"
SOURCES = [
    TESTS / "TestMain.cpp",
    TESTS / "test_burn_control.cpp",
    TESTS / "test_matrix_text.cpp",
    TESTS / "test_panel_logic.cpp",
    TESTS / "host" / "FakeBoard.cpp",
    SKETCH / "BurnEngine.cpp",
    SKETCH / "FanControl.cpp",
    SKETCH / "SystemData.cpp",
    SKETCH / "MatrixText.cpp",
    SKETCH / "PanelLogic.cpp",
]
EXE = BUILD / ("firmware_tests" + (".exe" if os.name == "nt" else ""))


def msvc_environment():
    """Return the environment vcvars64.bat sets up, or None without Visual C++."""
    program_files = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")
    vswhere = Path(program_files) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if not vswhere.exists():
        return None
    install = subprocess.run(
        [str(vswhere), "-latest", "-products", "*",
         "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"],
        capture_output=True, text=True).stdout.strip()
    vcvars = Path(install) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat" if install else None
    if not vcvars or not vcvars.exists():
        return None
    dump = subprocess.run(f'"{vcvars}" >nul && set', shell=True, capture_output=True, text=True).stdout
    return dict(line.split("=", 1) for line in dump.splitlines() if "=" in line)


def build():
    BUILD.mkdir(parents=True, exist_ok=True)
    includes = [TESTS / "host", SKETCH]
    gxx = shutil.which("g++") or shutil.which("clang++")
    if gxx:
        command = [gxx, "-std=c++17", "-Wall", "-g", "-o", str(EXE)]
        command += [f"-I{path}" for path in includes] + [str(s) for s in SOURCES]
        return subprocess.run(command).returncode == 0
    env = msvc_environment()
    if env is None:
        sys.exit("No C++ compiler found: install g++/clang++, or Visual Studio with C++ tools.")
    # Windows looks programs up on this process's PATH, not env's, so resolve cl here.
    search_path = next((value for key, value in env.items() if key.upper() == "PATH"), "")
    cl = shutil.which("cl", path=search_path)
    if not cl:
        sys.exit("Visual Studio was found, but its C++ compiler (cl.exe) was not.")
    command = [cl, "/nologo", "/std:c++17", "/EHsc", "/W3", "/Zi", "/D_CRT_SECURE_NO_WARNINGS",
               f"/Fo{BUILD}\\", f"/Fd{BUILD}\\", f"/Fe{EXE}"]
    command += [f"/I{path}" for path in includes] + [str(s) for s in SOURCES]
    result = subprocess.run(command, env=env, capture_output=True, text=True)
    # cl echoes each file name; show only diagnostics.
    for line in result.stdout.splitlines():
        if ": error" in line or ": warning" in line or ": fatal" in line:
            print(line)
    return result.returncode == 0


def main():
    if not build():
        print("Build failed.")
        return 1
    names = subprocess.run([str(EXE), "--list"], capture_output=True, text=True,
                           check=True).stdout.split()
    failed = []
    for name in names:
        run = subprocess.run([str(EXE), name], capture_output=True, text=True)
        print(f"{'PASS' if run.returncode == 0 else 'FAIL'}  {name}")
        if run.returncode != 0:
            failed.append(name)
            print(run.stdout.rstrip())
    print(f"\n{len(names) - len(failed)} of {len(names)} tests passed.")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
