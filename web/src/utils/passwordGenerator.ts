const LOWER = 'abcdefghijklmnopqrstuvwxyz'
const UPPER = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'
const DIGITS = '0123456789'
const SYMBOLS = '!@#$%^&*()-_=+[]{}?'

const WORDLIST = [
  'amber', 'anchor', 'apple', 'atlas', 'autumn', 'badge', 'bamboo', 'beacon', 'berry', 'birch',
  'breeze', 'bridge', 'brook', 'cabin', 'canvas', 'canyon', 'cedar', 'chalet', 'citrus', 'cloud',
  'clover', 'cobalt', 'comet', 'coral', 'crisp', 'crystal', 'daisy', 'dawn', 'delta', 'ember',
  'falcon', 'fennel', 'fern', 'fjord', 'flora', 'forest', 'fossil', 'garden', 'garnet', 'glacier',
  'granite', 'grove', 'harbor', 'hazel', 'horizon', 'island', 'ivory', 'jasper', 'juniper', 'kayak',
  'kernel', 'lagoon', 'lantern', 'larch', 'laurel', 'lemon', 'linen', 'lotus', 'maple', 'marble',
  'meadow', 'melon', 'mesa', 'mint', 'mosaic', 'moss', 'nectar', 'nebula', 'nordic', 'oak',
  'oasis', 'olive', 'opal', 'orbit', 'orchid', 'otter', 'paper', 'pebble', 'pepper', 'petal',
  'pine', 'planet', 'plaza', 'plum', 'pocket', 'poplar', 'prairie', 'prism', 'quartz', 'quiet',
  'rain', 'raven', 'reed', 'ridge', 'ripple', 'river', 'robin', 'saffron', 'sage', 'sand',
  'shell', 'sierra', 'silk', 'silver', 'slate', 'snow', 'solar', 'spruce', 'star', 'stone',
  'stream', 'studio', 'summit', 'sunlit', 'table', 'tempo', 'thistle', 'timber', 'topaz', 'trail',
  'tulip', 'umber', 'valley', 'velvet', 'verve', 'violet', 'walnut', 'wave', 'willow', 'winter',
]

function randomInt(max: number): number {
  const arr = new Uint32Array(1)
  const limit = Math.floor(0x100000000 / max) * max
  let val = 0
  do {
    crypto.getRandomValues(arr)
    val = arr[0] ?? 0
  } while (val >= limit)
  return val % max
}

export interface PasswordOptions {
  length?: number
  uppercase?: boolean
  digits?: boolean
  symbols?: boolean
}

export function generateRandomPassword(options: PasswordOptions = {}): string {
  const length = Math.max(8, Math.min(64, options.length ?? 20))
  const useUpper = options.uppercase ?? true
  const useDigits = options.digits ?? true
  const useSymbols = options.symbols ?? true

  let charset = LOWER
  const required: string[] = [LOWER[randomInt(LOWER.length)]!]
  if (useUpper) {
    charset += UPPER
    required.push(UPPER[randomInt(UPPER.length)]!)
  }
  if (useDigits) {
    charset += DIGITS
    required.push(DIGITS[randomInt(DIGITS.length)]!)
  }
  if (useSymbols) {
    charset += SYMBOLS
    required.push(SYMBOLS[randomInt(SYMBOLS.length)]!)
  }

  const chars: string[] = [...required]
  while (chars.length < length) {
    chars.push(charset[randomInt(charset.length)]!)
  }
  // Fisher-Yates shuffle
  for (let i = chars.length - 1; i > 0; i--) {
    const j = randomInt(i + 1)
    const tmp = chars[i]!
    chars[i] = chars[j]!
    chars[j] = tmp
  }
  return chars.join('')
}

export function generatePassphrase(words = 4, separator = '-'): string {
  const count = Math.max(3, Math.min(8, words))
  const chosen: string[] = []
  for (let i = 0; i < count; i++) {
    const w = WORDLIST[randomInt(WORDLIST.length)]!
    chosen.push(w.charAt(0).toUpperCase() + w.slice(1))
  }
  // Add a 2-digit number at end for extra entropy
  chosen.push(String(10 + randomInt(90)))
  return chosen.join(separator)
}

export function scorePassphraseStrength(value: string): {
  label: string
  hint: string
  color: string
  pct: number
} {
  if (!value) return { label: '', hint: '', color: 'bg-border-strong', pct: 0 }
  let score = 0
  if (value.length >= 8) score++
  if (value.length >= 12) score++
  if (value.length >= 18) score++
  if (/[A-Z]/.test(value) && /[a-z]/.test(value)) score++
  if (/\d/.test(value)) score++
  if (/[^A-Za-z0-9]/.test(value)) score++
  if (score <= 2) return { label: 'Weak', hint: 'Try adding a few more words or numbers.', color: 'bg-danger', pct: 28 }
  if (score <= 4) return { label: 'Good', hint: 'Solid everyday protection.', color: 'bg-warning', pct: 65 }
  return { label: 'Strong', hint: 'Excellent — very hard to guess.', color: 'bg-accent', pct: 100 }
}
