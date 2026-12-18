"""Check repository links and public C/Rust signatures without either SDK."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return path.read_text(encoding="utf-8")


def check_links(doc):
    for target in re.findall(r"\]\(([^)]+)\)", read(doc)):
        if "://" in target:
            continue
        name, _, anchor = target.partition("#")
        path = doc.parent / name if name else doc
        if not path.is_file():
            raise ValueError(f"{doc}: missing {target}")
        if anchor:
            headings = re.findall(r"^#+ (.+)$", read(path), re.MULTILINE)
            ids = {re.sub(r"[^\w -]", "", h.lower()).replace(" ", "-") for h in headings}
            if anchor not in ids:
                raise ValueError(f"{doc}: missing heading {target}")


def main():
    for doc in [ROOT / "README.md", *sorted((ROOT / "docs").glob("*.md"))]:
        check_links(doc)

    api = read(ROOT / "docs/api.md")
    header = read(ROOT / "shared/include/rpesp/bsp.h")
    rust = read(ROOT / "rust/rpesp/src/lib.rs")
    declarations = re.findall(r"^\w+ rpesp_\w+\([^;]*\);", header, re.MULTILINE)
    methods = re.findall(r"pub fn (\w+\([^{]+) \{", rust)
    if not declarations or not methods:
        raise ValueError("No public signatures found")
    expected = {" ".join(s.split()) for s in declarations}
    actual = set("".join(re.findall(r"^```c\n(.*?)^```", api, re.MULTILINE | re.DOTALL)).splitlines())
    for signature in sorted(actual ^ expected):
        print("C signature mismatch:", signature)
    missing = [s for s in methods if s not in api]
    for signature in missing:
        print("Rust signature missing:", signature)
    if actual != expected or missing:
        raise SystemExit(1)
    print(f"Links OK, {len(expected)} C and {len(methods)} Rust signatures checked")


if __name__ == "__main__":
    main()
