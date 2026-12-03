"""Generate names from the exact SXML headers used to build the frontend."""
import re
import sys
from pathlib import Path

header = Path(sys.argv[1]).read_text()
for group in ("kind", "operator", "axis", "field"):
    block = re.search(
        rf"typedef enum sxml_ast_{group} \{{(.*?)\}} sxml_ast_{group};", header, re.S)[1]
    names = re.findall(rf"^\s*(SXML_AST_{group.upper()}_([A-Z][A-Z_0-9]*))\b", block, re.M)
    print(f"static const char *const {group}_names[] = {{")
    for symbol, name in names:
        print(f'    [{symbol}] = "{name.lower()}",')
    print("};")
