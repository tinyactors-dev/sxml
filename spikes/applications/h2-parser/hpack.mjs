import { staticPairs, codes, lengths } from "./hpack-tables.mjs";

const encode = new TextEncoder();
const fixed = staticPairs.map(pair => pair.map(value => encode.encode(value)));
const trie = [{}];
for (let symbol = 0; symbol < codes.length; symbol++) {
  let node = 0;
  for (let shift = lengths[symbol] - 1; shift >= 0; shift--) {
    const bit = (codes[symbol] >>> shift) & 1;
    if (trie[node][bit] === undefined) {
      trie[node][bit] = trie.length;
      trie.push({});
    }
    node = trie[node][bit];
  }
  trie[node].symbol = symbol;
}

function huffman(bytes) {
  // Five bits is the shortest code. Never allocate in proportion to header values claimed on the wire.
  const out = new Uint8Array(Math.floor(bytes.length * 8 / 5));
  let n = 0, node = 0, tailBits = 0, ones = true;
  for (const byte of bytes) {
    for (let i = 7; i >= 0; i--) {
      const bit = (byte >>> i) & 1;
      node = trie[node][bit];
      tailBits++;
      ones = ones && bit === 1;
      const symbol = trie[node]?.symbol;
      if (node === undefined || symbol === 256) throw Error("invalid Huffman code");
      if (symbol !== undefined) {
        out[n++] = symbol;
        node = 0; tailBits = 0; ones = true;
      }
    }
  }
  if (tailBits > 7 || !ones) throw Error("invalid Huffman padding");
  return out.slice(0, n);
}

class Cursor {
  constructor(bytes) { this.bytes = bytes; this.at = 0; }
  integer(bits) {
    if (this.at === this.bytes.length) throw Error("missing HPACK integer");
    const mask = (1 << bits) - 1;
    let n = this.bytes[this.at++] & mask;
    if (n < mask) return n;
    for (let scale = 1; scale <= 2 ** 49 && this.at < this.bytes.length; scale *= 128) {
      const next = this.bytes[this.at++];
      n += (next & 127) * scale;
      if (!Number.isSafeInteger(n)) break;
      if (next < 128) return n;
    }
    throw Error("incomplete or oversized HPACK integer");
  }
  string() {
    const coded = this.bytes[this.at] & 128;
    const length = this.integer(7);
    if (length > this.bytes.length - this.at) throw Error("short HPACK string");
    const bytes = this.bytes.subarray(this.at, this.at + length);
    this.at += length;
    return coded ? huffman(bytes) : bytes;
  }
}

export class Decoder {
  constructor(maxList) {
    this.maxList = maxList;
    this.allowed = 4096;
    this.capacity = 4096;
    this.required = Infinity;
    this.entries = [];
    this.bytes = 0;
  }
  setAllowed(value) {
    if (value < this.capacity) this.required = Math.min(this.required, value);
    this.allowed = value;
  }
  indexed(i) {
    const pair = i <= fixed.length ? fixed[i - 1] : this.entries[i - fixed.length - 1];
    if (!pair) throw Error("unknown HPACK index");
    return pair;
  }
  trim(limit) {
    while (this.entries.length && this.bytes > limit) {
      const [name, value] = this.entries.pop();
      this.bytes -= name.length + value.length + 32;
    }
  }
  decode(bytes) {
    const c = new Cursor(bytes), fields = [];
    let listBytes = 0, updates = 0, firstUpdate = 0;
    while (c.at < bytes.length) {
      const tag = bytes[c.at];
      if ((tag & 224) === 32) {
        const size = c.integer(5);
        if (fields.length || size > this.allowed || size > this.required ||
            updates >= 2 || (updates === 1 && size < firstUpdate)) throw Error("invalid HPACK size update");
        if (updates++ === 0) firstUpdate = size;
        this.capacity = size;
        this.required = Infinity;
        this.trim(size);
        continue;
      }
      if (this.required !== Infinity) throw Error("missing HPACK size update");
      let name, value;
      const add = (tag & 192) === 64;
      if (tag & 128) {
        [name, value] = this.indexed(c.integer(7));
      } else {
        const idx = c.integer(add ? 6 : 4);
        name = idx ? this.indexed(idx)[0] : c.string();
        value = c.string();
      }
      const size = name.length + value.length + 32;
      listBytes += size;
      if (listBytes > this.maxList) throw new RangeError("local decoded field-list limit");
      if (add) {
        this.trim(this.capacity - size);
        if (size <= this.capacity) {
          this.entries.unshift([name.slice(), value.slice()]);
          this.bytes += size;
        }
      }
      fields.push({name: name.slice(), value: value.slice(), sensitive: (tag & 240) === 16});
    }
    if (this.required !== Infinity) throw Error("missing HPACK size update");
    return fields;
  }
}
