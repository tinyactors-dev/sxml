"""Generate reproducible hit/miss keys from an imported OSM SQLite database."""
import random
import sqlite3
import sys
from pathlib import Path

database, output, requested = sys.argv[1:]
requests = int(requested)
rng = random.Random(93844)
with sqlite3.connect(database) as db:
    count = db.execute("SELECT count(*) FROM node").fetchone()[0]
    indices = rng.sample(range(count), max(32, requests))[:requests]
    ids = [
        db.execute("SELECT id FROM node ORDER BY id LIMIT 1 OFFSET ?", (i,)).fetchone()[0]
        for i in indices
    ]
for i in range(requests):
    if i in (2, 8, 15, 23, 29) or (i >= 32 and i % 7 == 2):
        ids[i] = -(i + 1)
Path(output).write_text("".join(f"{key}\n" for key in ids))
