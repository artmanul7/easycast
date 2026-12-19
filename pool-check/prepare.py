# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate the include locally from the checked-out Flycast tree."""
from pathlib import Path
import sys

folder = Path(__file__).resolve().parent
src = (Path(sys.argv[1]) if len(sys.argv) > 1 else folder.parent) / "core/rend/vulkan"
chunks = []
for name, boundary in (("commandpool.h", "class CommandPool"), ("commandpool.cpp", "void CommandPool::Init")):
    text = (src / name).read_text(encoding="utf-8")
    chunks.extend([text[:text.index("*/") + 2], text[text.index(boundary):]])
if "CommandPoolResetFlags resetFlags" not in chunks[1]:
    raise SystemExit("Check out the texture-pool change first.")
(folder / "pool_impl.inc").write_text("\n".join(chunks), encoding="utf-8")
