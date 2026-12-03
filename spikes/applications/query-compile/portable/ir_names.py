"""Use the names and indices from the exact headers linked by the build bridge."""
from pathlib import Path
import re
import sys

root = Path(sys.argv[1])
for path, enum, prefix, table in (
    ('src/ir_internal.h', 'ir_expression_kind', 'IR_EXPRESSION_KIND', 'instruction'),
    ('src/ir_internal.h', 'ir_binary_operator', 'IR_BINARY_OPERATOR', 'binary_op'),
    ('include/sxml/tree.h', 'axis', 'AXIS', 'axis'),
    ('include/sxml/types.h', 'node_kind', 'NODE_KIND', 'node_kind'),
):
    source = (root / path).read_text()
    block = source.split(f'typedef enum sxml_{enum} {{')[1].split('}')[0]
    print(f'static const char *const sem_{table}[] = {{')
    for symbol, suffix in re.findall(rf'^\s*(SXML_{prefix}_([A-Z_0-9]+))\b', block, re.M):
        print(f'    [{symbol}] = "{suffix.lower()}",')
    print('};')
