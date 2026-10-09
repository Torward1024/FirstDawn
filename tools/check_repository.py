"""Check tracked and visible untracked files; never read original file contents."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
result = subprocess.run(
    ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"],
    cwd=root, check=True, capture_output=True,
)
forbidden_roots = {"source_resources", "local", "cache", "save", "libs", "build", "dist", "tmp", ".deps",
                   ".agents", ".claude", ".codex", ".cursor", ".roo"}
forbidden_extensions = {".pic", ".pal", ".cvl", ".sve", ".map", ".cv", ".dta", ".exe", ".dll"}
bad = []
for encoded in result.stdout.split(b"\0"):
    if not encoded:
        continue
    name = encoded.decode("utf-8")
    path = Path(name)
    local_instructions = path.name.upper().startswith(("AGENTS", "CLAUDE")) and path.suffix.lower() == ".md"
    managed_engine = len(path.parts) >= 2 and tuple(part.lower() for part in path.parts[:2]) == ("engine", "scrp")
    internal_journal = path.name.lower() == "changelog.internal.md"
    if path.parts[0].lower() in forbidden_roots or path.suffix.lower() in forbidden_extensions or local_instructions or managed_engine or internal_journal:
        bad.append(name)
if bad:
    print("Files that must stay local:")
    print("\n".join(bad))
    sys.exit(1)
print("Repository boundary check passed")
