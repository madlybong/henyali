/**
 * Minimal zero-dependency QR Code SVG generator (Byte mode, ECC level L, Versions 1–6).
 * Strictly offline — the Emergency Recovery Card key NEVER leaves the user's device.
 */

const EXP = new Uint8Array(512)
const LOG = new Uint8Array(256)

function initTables(): void {
  let x = 1
  for (let i = 0; i < 255; i++) {
    EXP[i] = x
    LOG[x] = i
    x <<= 1
    if (x & 0x100) x ^= 0x11d
  }
  for (let i = 255; i < 512; i++) {
    EXP[i] = EXP[i - 255]!
  }
}
initTables()

function gfMul(a: number, b: number): number {
  if (a === 0 || b === 0) return 0
  return EXP[LOG[a]! + LOG[b]!]!
}

function rsGeneratorPoly(degree: number): Uint8Array {
  let poly = new Uint8Array([1])
  for (let i = 0; i < degree; i++) {
    const next = new Uint8Array(poly.length + 1)
    for (let j = 0; j < poly.length; j++) {
      next[j] = next[j]! ^ poly[j]!
      next[j + 1] = next[j + 1]! ^ gfMul(poly[j]!, EXP[i]!)
    }
    poly = next
  }
  return poly
}

function rsEncode(data: Uint8Array, ecCount: number): Uint8Array {
  const gen = rsGeneratorPoly(ecCount)
  const res = new Uint8Array(data.length + ecCount)
  res.set(data)
  for (let i = 0; i < data.length; i++) {
    const coef = res[i]!
    if (coef !== 0) {
      for (let j = 0; j < gen.length; j++) {
        res[i + j] = res[i + j]! ^ gfMul(gen[j]!, coef)
      }
    }
  }
  return res.slice(data.length)
}

interface QrVersionSpec {
  version: number
  size: number
  dataBytes: number
  ecBytes: number
  alignCenters: number[]
}

// Single-block ECC-L specs (Versions 1..5 cover up to 106 UTF-8 bytes — plenty for 69-char Recovery Key)
const VERSION_SPECS: QrVersionSpec[] = [
  { version: 1, size: 21, dataBytes: 19, ecBytes: 7, alignCenters: [] },
  { version: 2, size: 25, dataBytes: 34, ecBytes: 10, alignCenters: [6, 18] },
  { version: 3, size: 29, dataBytes: 55, ecBytes: 15, alignCenters: [6, 22] },
  { version: 4, size: 33, dataBytes: 80, ecBytes: 20, alignCenters: [6, 26] },
  { version: 5, size: 37, dataBytes: 108, ecBytes: 26, alignCenters: [6, 30] },
]

// Format bits for ECC-L (01) + Mask 0 (000), BCH-encoded & XORed with 101010000010010
const FORMAT_INFO_L_M0 = 0x77c4

function chooseSpec(byteLen: number): QrVersionSpec {
  // Byte mode overhead: 4-bit mode + 8-bit length + 4-bit terminator = 2 bytes
  for (const spec of VERSION_SPECS) {
    if (byteLen + 2 <= spec.dataBytes) return spec
  }
  throw new Error('QR payload exceeds supported version 5 capacity (106 bytes)')
}

function buildCodewords(bytes: Uint8Array, spec: QrVersionSpec): Uint8Array {
  const bits: number[] = []
  const pushBits = (val: number, len: number) => {
    for (let i = len - 1; i >= 0; i--) bits.push((val >> i) & 1)
  }

  pushBits(0b0100, 4) // Byte mode
  pushBits(bytes.length, 8)
  for (const b of bytes) pushBits(b, 8)

  const maxBits = spec.dataBytes * 8
  const termLen = Math.min(4, maxBits - bits.length)
  pushBits(0, termLen)
  while (bits.length % 8 !== 0) bits.push(0)

  const data = new Uint8Array(spec.dataBytes)
  for (let i = 0; i < bits.length / 8; i++) {
    let byte = 0
    for (let j = 0; j < 8; j++) byte = (byte << 1) | (bits[i * 8 + j] ?? 0)
    data[i] = byte
  }
  const pad = [0xec, 0x11]
  let p = 0
  for (let i = bits.length / 8; i < spec.dataBytes; i++) {
    data[i] = pad[p % 2]!
    p++
  }

  const ec = rsEncode(data, spec.ecBytes)
  const out = new Uint8Array(data.length + ec.length)
  out.set(data, 0)
  out.set(ec, data.length)
  return out
}

export function encodeQrMatrix(text: string): boolean[][] {
  const bytes = new TextEncoder().encode(text)
  const spec = chooseSpec(bytes.length)
  const n = spec.size
  const modules: boolean[][] = Array.from({ length: n }, () => Array(n).fill(false))
  const reserved: boolean[][] = Array.from({ length: n }, () => Array(n).fill(false))

  const setFixed = (r: number, c: number, val: boolean) => {
    if (r < 0 || r >= n || c < 0 || c >= n) return
    modules[r]![c] = val
    reserved[r]![c] = true
  }

  const drawFinder = (top: number, left: number) => {
    for (let r = -1; r <= 7; r++) {
      for (let c = -1; c <= 7; c++) {
        const rr = top + r
        const cc = left + c
        if (rr < 0 || rr >= n || cc < 0 || cc >= n) continue
        const inBorder = r >= 0 && r <= 6 && c >= 0 && c <= 6
        const onOuter = inBorder && (r === 0 || r === 6 || c === 0 || c === 6)
        const inCore = r >= 2 && r <= 4 && c >= 2 && c <= 4
        setFixed(rr, cc, onOuter || inCore)
      }
    }
  }

  drawFinder(0, 0)
  drawFinder(0, n - 7)
  drawFinder(n - 7, 0)

  // Timing patterns
  for (let i = 8; i < n - 8; i++) {
    setFixed(6, i, i % 2 === 0)
    setFixed(i, 6, i % 2 === 0)
  }

  // Alignment patterns
  for (const ar of spec.alignCenters) {
    for (const ac of spec.alignCenters) {
      if (reserved[ar]![ac]) continue
      for (let r = -2; r <= 2; r++) {
        for (let c = -2; c <= 2; c++) {
          const dist = Math.max(Math.abs(r), Math.abs(c))
          setFixed(ar + r, ac + c, dist !== 1)
        }
      }
    }
  }

  // Reserve format info cells & dark module
  for (let i = 0; i <= 8; i++) {
    if (!reserved[8]![i]) setFixed(8, i, false)
    if (!reserved[i]![8]) setFixed(i, 8, false)
  }
  for (let i = 0; i < 8; i++) {
    setFixed(8, n - 1 - i, false)
    setFixed(n - 1 - i, 8, false)
  }
  setFixed(n - 8, 8, true)

  // Write format info bits (ECC-L, Mask 0)
  for (let i = 0; i < 15; i++) {
    const bit = ((FORMAT_INFO_L_M0 >> i) & 1) === 1
    // Horizontal copy
    if (i < 6) modules[8]![i] = bit
    else if (i < 8) modules[8]![i + 1] = bit
    else modules[8]![n - 15 + i] = bit
    // Vertical copy
    if (i < 8) modules[n - 1 - i]![8] = bit
    else if (i < 9) modules[15 - i]![8] = bit
    else modules[14 - i]![8] = bit
  }

  // Place data bits in zig-zag columns, applying mask 0: (r + c) % 2 === 0
  const codewords = buildCodewords(bytes, spec)
  let bitIdx = 0
  let up = true
  for (let col = n - 1; col >= 1; col -= 2) {
    if (col === 6) col--
    for (let step = 0; step < n; step++) {
      const r = up ? n - 1 - step : step
      for (let dx = 0; dx < 2; dx++) {
        const c = col - dx
        if (reserved[r]![c]) continue
        const byteIdx = Math.floor(bitIdx / 8)
        const bitOffset = 7 - (bitIdx % 8)
        const rawBit = byteIdx < codewords.length ? ((codewords[byteIdx]! >> bitOffset) & 1) === 1 : false
        bitIdx++
        const masked = (r + c) % 2 === 0 ? !rawBit : rawBit
        modules[r]![c] = masked
      }
    }
    up = !up
  }

  return modules
}

export function renderQrSvg(text: string, sizePx = 148, quietZone = 3): string {
  const matrix = encodeQrMatrix(text)
  const dim = matrix.length + quietZone * 2
  let path = ''
  for (let r = 0; r < matrix.length; r++) {
    for (let c = 0; c < matrix.length; c++) {
      if (matrix[r]![c]) {
        path += `M${c + quietZone},${r + quietZone}h1v1h-1z`
      }
    }
  }
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${dim} ${dim}" width="${sizePx}" height="${sizePx}" shape-rendering="crispEdges" role="img" aria-label="Emergency Recovery Key QR Code"><rect width="${dim}" height="${dim}" fill="#ffffff"/><path d="${path}" fill="#111317"/></svg>`
}
