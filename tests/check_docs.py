"""Check current guides against file paths, CLI options, settings and sample inventory."""
from pathlib import Path
import json
import re

ROOT = Path(__file__).resolve().parents[1]


def prose(text):
    return re.sub(r"```.*?```", "", text, flags=re.S)


HISTORICAL_GUIDE = re.compile(
    r"(?:修正|変更|更新|改訂|リリース)履歴|(?:開発|実装|修正|変更|設計)の?経緯"
    r"|これまでどおり|従来(?:の|は|と|どおり)|旧版|旧仕様"
    r"|前(?:の|回の)バージョン|[vV]\d+(?:\.\d+)*(?:では|から|への移行)"
    r"|^#{1,6}[^\n]*（[vV]\d+(?:\.\d+)*）"
    r"|^#{1,6}\s+(?:changelog|release notes|revision history|version history)\b"
    r"|(?:REVIEW(?:_V\d+)?|CHANGES|CHANGELOG)\.md",
    re.M | re.I,
)


def main():
    files = sorted(path for path in ROOT.rglob("*.md")
                   if not {"build", ".git", "__pycache__"}.intersection(path.relative_to(ROOT).parts))
    errors = []
    texts = {}
    for path in files:
        text = path.read_text(encoding="utf-8")
        texts[path] = text
        if len(re.findall(r"^```", text, re.M)) % 2:
            errors.append(f"{path.relative_to(ROOT)}: unclosed code fence")
        for target in re.findall(r"\[[^\]\n]+\]\(([^\s()]+)\)", text):
            if re.match(r"[a-zA-Z]+://", target) or target.startswith("#"):
                continue
            if not (path.parent / target.split("#", 1)[0]).exists():
                errors.append(f"{path.relative_to(ROOT)}: missing link {target}")
        if HISTORICAL_GUIDE.search(prose(text)):
            errors.append(f"{path.relative_to(ROOT)}: historical guide reference")

    customize = texts[ROOT / "docs/CUSTOMIZE.md"]
    operations = texts[ROOT / "docs/OPERATIONS.md"]
    headings = re.findall(r"^#{2,3} (\d+(?:\.\d+)?)\.? ", customize, re.M)
    if len(set(headings)) != len(headings):
        errors.append("CUSTOMIZE: duplicate chapter number")
    for ref in re.findall(r"(?<![\d.])(\d+(?:\.\d+)?)節", prose(customize)):
        if ref not in headings:
            errors.append(f"CUSTOMIZE: missing chapter {ref}")
    blocks = re.findall(r"\*\*コード (\w+)（[^\n]+）\*\*\n\n```cpp\n", customize)
    if len(set(blocks)) != len(blocks):
        errors.append("CUSTOMIZE: duplicate snippet identifier")

    header = (ROOT / "ahc_visualizer.hpp").read_text(encoding="utf-8")
    cli = header.split("inline Options parse_options(", 1)[1].split("if (o.help)", 1)[0]
    options = set(re.findall(r'key == "(--[a-z-]*)"', cli))
    for name in options:
        for label, text in [("CUSTOMIZE", customize), ("OPERATIONS", operations)]:
            if f"`{name}" not in text:
                errors.append(f"{label}: undocumented CLI option {name}")
    grid = header.split("struct GridOptions {", 1)[1].split("detail::CellCallbacks detail_cells;", 1)[0]
    grid = re.sub(r"//[^\n]*", "", grid)
    # Remove nested type arguments so commas inside map/function types are not field separators.
    while re.search(r"<[^<>]*>", grid):
        grid = re.sub(r"<[^<>]*>", "", grid)
    fields = set()
    for declaration in grid.split(";"):
        fields.update(re.findall(r"\b([A-Za-z_]\w*)\s*(?:=[^,]*)?(?:,|$)", declaration.strip()))
    for field in fields:
        if not re.search(rf"\b{re.escape(field)}\b", customize):
            errors.append(f"CUSTOMIZE: undocumented GridOptions field {field}")
    examples = texts[ROOT / "docs/EXAMPLES.md"]
    names = [p.parent.name for p in sorted((ROOT / "examples").glob("*/problem.cpp"))]
    for name in names:
        if name not in examples:
            errors.append(f"EXAMPLES: missing sample {name}")

    if errors:
        raise SystemExit("\n".join(errors))
    print(json.dumps({"status": "passed", "guides": len(files), "cpp_blocks": len(blocks),
                      "cli_options": len(options), "grid_fields": len(fields),
                      "samples": len(names)}, ensure_ascii=False))


if __name__ == "__main__":
    main()
