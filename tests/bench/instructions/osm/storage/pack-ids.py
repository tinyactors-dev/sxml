"""Pack the CLI's streamed integer IDs into a relocatable column image."""
import struct
import sys

with open(sys.argv[1], "w+b") as output:
    output.write(struct.pack("<8sQ", b"SXMLID01", 0))
    buffer = bytearray()
    count = 0
    for line in sys.stdin.buffer:
        buffer.extend(struct.pack("<q", int(line)))
        count += 1
        if len(buffer) >= 65536:
            output.write(buffer)
            buffer.clear()
    output.write(buffer)
    output.seek(8)
    output.write(struct.pack("<Q", count))
