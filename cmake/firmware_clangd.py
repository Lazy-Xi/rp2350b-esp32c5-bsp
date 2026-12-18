"""Provide clangd with the firmware compiler's implicit C++ paths even without --query-driver."""
import json
import os
import re
from pathlib import Path
import subprocess
import sys


def generate():
    database = Path("compile_commands.json")
    if not database.exists():
        return
    entries = json.loads(database.read_text(encoding="utf-8"))
    if sys.argv[2] == "rp":
        # Match the Arm multilib selected by Pico SDK for the BSP.
        command = next(e["command"] for e in entries if e["file"].endswith("board.cpp"))
        flags = re.findall(r"(?<!\S)-m\S+", command)
    else:
        flags = ["@toolchain/cxxflags"]
    result = subprocess.run(
        [sys.argv[1], *flags, "-E", "-v", "-x", "c++", "-"],
        input="", text=True, capture_output=True, env={**os.environ, "LC_ALL": "C"},
    )
    search = result.stderr.partition("#include <...> search starts here:")[2]
    paths = [Path(line.strip()) for line in search.partition("End of search list.")[0].splitlines()
             if line.strip() and Path(line.strip()).is_dir()]
    if result.returncode or not paths:
        print("Could not query firmware C++ headers for clangd", file=sys.stderr)
        return
    # Keep GCC's search order. In particular, picolibc must precede newlib.
    includes = " ".join(f'-isystem "{path.resolve().as_posix()}"' for path in paths)

    for entry in entries:
        if entry["file"].endswith(".cpp"):
            entry["command"] += " " + includes
    output = Path("clangd/compile_commands.json")
    output.parent.mkdir(exist_ok=True)
    data = json.dumps(entries, ensure_ascii=False)
    if not output.exists() or output.read_text(encoding="utf-8") != data:
        output.write_text(data, encoding="utf-8")


if __name__ == "__main__":
    generate()
