"""Compile production slide/parser and button functions with a simulated CE backend.

Usage: python tests/run_slide_host_tests.py
Requires the installed VS2008 desktop C compiler; no device or touch injection.
"""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/ce_oem_touch.c").read_text()
source = source.replace('#include "ce_oem_button.h"\n', '')


def section(start, end):
    begin = source.index(start)
    return source[begin:source.index(end, begin)]


vs = Path(os.environ.get("VS_ROOT", r"C:\Program Files (x86)\Microsoft Visual Studio 9.0"))
with tempfile.TemporaryDirectory(prefix="ce-slide-tests-", ignore_cleanup_errors=True) as directory:
    output = Path(directory)
    queue_type = section("typedef struct TouchQueue", "static void cleanup_log")
    queue_type = queue_type.replace("static int verify_native_record_abi(TouchQueue *q);\n", "")
    (output / "queue_type.h").write_text(queue_type)
    functions = section("static int find_receivers", "static void announce_receivers")
    functions += section("static int submit_frame", "static int verify_native_record_abi")
    functions += section("static void contact_position", "static int uint_arg")
    functions += source[source.index("static int uint_arg"):].replace("int main(", "static int cli_main(", 1)
    (output / "under_test.h").write_text(functions)
    (output / "tests.c").write_text((root / "tests/slide_host_tests.c").read_text())
    build = output / "build.cmd"
    build.write_text(
        '@echo off\n'
        f'call "{vs / "Common7/Tools/vsvars32.bat"}"\n'
        'if errorlevel 1 exit /b 1\n'
        'cl /nologo /TC /W4 /WX /O1 /D_CRT_SECURE_NO_WARNINGS tests.c /Fetests.exe\n'
        'if errorlevel 1 exit /b 1\n'
        'tests.exe\n'
        'exit /b %errorlevel%\n'
    )
    result = subprocess.run(["cmd", "/c", str(build)], cwd=output,
                            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        print(result.stdout)
    else:
        print(next(line for line in result.stdout.splitlines() if line.startswith("SLIDE_HOST_TESTS")))
    if result.returncode:
        raise SystemExit(result.returncode)
    button = (root / "src/ce_oem_button.h").read_text()
    pure = button[:button.index("static int button_memory")]
    lifecycle = button[button.index("static int release_button"):]
    (output / "button_wire.h").write_text(pure)
    (output / "button_lifecycle.h").write_text(lifecycle)
    (output / "tests.c").write_text((root / "tests/button_host_tests.c").read_text())
    result = subprocess.run(["cmd", "/c", str(build)], cwd=output,
                            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        print(result.stdout)
    else:
        print(next(line for line in result.stdout.splitlines() if line.startswith("BUTTON_HOST_TESTS")))
    raise SystemExit(result.returncode)
