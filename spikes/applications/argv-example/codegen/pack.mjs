function readDecimal(w, start) {
  const size = w.length - start;
  if (size < 1 || size > 2) return -1;
  let n = 0;
  for (let i = start; i < w.length; i++) {
    const digit = w[i] - 48;
    if (digit < 0 || digit >= 10) return -1;
    n = n * 10 + digit;
  }
  return n < 1 || n > 64 ? -2 : n;
}

function diagnostic(code, word, offset) {
  return { kind: "diagnostic", code, word, offset };
}

// words is an array of Uint8Array views containing contract-valid UTF-8 words.
export function parse_args(words) {
  let verbose = false;
  let jobs = 1;
  const files = new Uint32Array(words.length);
  let count = 0;
  for (let i = 0; i < words.length; i++) {
    let w = words[i];
    let offset;
    if ((w.length === 2 && w[0] === 45 && w[1] === 45)) {
      for (let j = i + 1; j < words.length; j++) files[count++] = j + 1;
      break;
    } else if ((w.length === 2 && w[0] === 45 && w[1] === 118) || (w.length === 9 && w[0] === 45 && w[1] === 45 && w[2] === 118 && w[3] === 101 && w[4] === 114 && w[5] === 98 && w[6] === 111 && w[7] === 115 && w[8] === 101)) {
      verbose = true;
      continue;
    } else if ((w.length === 6 && w[0] === 45 && w[1] === 45 && w[2] === 106 && w[3] === 111 && w[4] === 98 && w[5] === 115)) {
      if (i + 1 === words.length) return diagnostic("missing-jobs", i + 1, 6);
      w = words[++i];
      offset = 0;
    } else if ((w.length >= 7 && w[0] === 45 && w[1] === 45 && w[2] === 106 && w[3] === 111 && w[4] === 98 && w[5] === 115 && w[6] === 61)) {
      offset = 7;
    } else {
      if (w.length > 1 && w[0] === 45) return diagnostic("unknown-option", i + 1, 0);
      files[count++] = i + 1;
      continue;
    }

    const value = readDecimal(w, offset);
    if (value === -1) return diagnostic("jobs-syntax", i + 1, offset);
    if (value === -2) return diagnostic("jobs-range", i + 1, offset);
    jobs = value;
  }
  return { kind: "options", verbose, jobs, files: files.subarray(0, count) };
}
