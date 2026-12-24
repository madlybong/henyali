import { describe, expect, it } from 'vitest'
import { generatePassphrase, generateRandomPassword, scorePassphraseStrength } from './passwordGenerator'

describe('passwordGenerator', () => {
  it('generates random passwords with requested length and character classes', () => {
    const pw = generateRandomPassword({ length: 24, uppercase: true, digits: true, symbols: true })
    expect(pw.length).toBe(24)
    expect(/[a-z]/.test(pw)).toBe(true)
    expect(/[A-Z]/.test(pw)).toBe(true)
    expect(/\d/.test(pw)).toBe(true)
    expect(/[^A-Za-z0-9]/.test(pw)).toBe(true)
    expect(scorePassphraseStrength(pw).label).toBe('Strong')
  })

  it('generates memorable passphrases with digits', () => {
    const phrase = generatePassphrase(4, '-')
    const parts = phrase.split('-')
    expect(parts.length).toBe(5)
    expect(/^\d{2}$/.test(parts[4]!)).toBe(true)
    expect(scorePassphraseStrength(phrase).label).toBe('Strong')
  })
})
