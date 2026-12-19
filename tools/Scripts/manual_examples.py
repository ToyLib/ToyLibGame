"""Extract compile-ready examples. Only write to the specified build folder."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[2] / "doc"
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)


def blocks(source):
    return re.findall(r"^```cpp\n(.*?)^```", source.read_text(encoding="utf8"), re.M | re.S)


for page in sorted((root / "reference/toylib").glob("[0-9]*.md")):
    examples = [s for s in blocks(page) if s.startswith("#include")]
    if not examples:
        raise SystemExit(f"Missing example in {page}")
    (out / (page.stem[:2] + ".cpp")).write_text("\n".join(examples), encoding="utf8")

for page in sorted((root / "reference/toykit").glob("0[1-4]-*.md")):
    examples = [s for s in blocks(page) if s.startswith("#include")]
    if not examples:
        raise SystemExit(f"Missing example in {page}")
    (out / ("Kit" + page.stem[:2] + ".cpp")).write_text("\n".join(examples), encoding="utf8")

for name, path in [("Meadow", "toykit/character-workflow.md"), ("SignalTap", "toykit/signal-tap.md"), ("SphereDemo", "toygen/README.md")]:
    code = "\n".join(blocks(root / path))
    (out / (name + ".h")).write_text(code, encoding="utf8")
    (out / (name + ".cpp")).write_text(
        f'#include "{name}.h"\nvoid construct{name}() {{ game_entry::{name}::Application app; }}\n',
        encoding="utf8")
