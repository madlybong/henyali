import { describe, expect, it } from 'vitest'
import { encodeQrMatrix, renderQrSvg } from './qrSvg'

describe('offline QR code generator', () => {
  it('encodes short payloads into a valid version 1 (21x21) matrix with finder patterns', () => {
    const m = encodeQrMatrix('HENYALI-TEST')
    expect(m.length).toBe(21)
    expect(m[0]?.length).toBe(21)
    // Top-left finder core
    expect(m[0]?.[0]).toBe(true)
    expect(m[3]?.[3]).toBe(true)
    expect(m[1]?.[1]).toBe(false)
    // Dark module at (4*version + 9, 8) -> (13, 8)
    expect(m[13]?.[8]).toBe(true)
  })

  it('encodes a full 69-char Crockford Base32 Emergency Recovery Key into an SVG', () => {
    const key = 'ABCD-EFGH-JKMN-PQRS-TVWX-YZ01-2345-6789-ABCD-EFGH-JKMN-PQRS-TVWX-YZ01'
    const matrix = encodeQrMatrix(key)
    expect(matrix.length).toBeGreaterThanOrEqual(33) // Version 4+
    const svg = renderQrSvg(key, 132, 3)
    expect(svg.startsWith('<svg ')).toBe(true)
    expect(svg.includes('<path d="M')).toBe(true)
    expect(svg.includes('</svg>')).toBe(true)
  })
})
