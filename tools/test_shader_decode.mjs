import assert from 'node:assert/strict';
import test from 'node:test';
import { decodeShader } from '../web/shader-runtime.mjs';

test('decodes ASCII', () => {
  assert.equal(decodeShader(Uint8Array.from([0x61, 0x62, 0x63])), 'abc');
});
test('prefers UTF-8 for a valid multibyte sequence', () => {
  assert.equal(decodeShader(Uint8Array.from([0xe7, 0x8c, 0xab])), '猫');
});
test('falls back to Shift-JIS when UTF-8 is invalid', () => {
  assert.equal(decodeShader(Uint8Array.from([0x82, 0xa0])), 'あ');
});
test('rejects a truncated sequence invalid in both encodings', () => {
  assert.throws(() => decodeShader(Uint8Array.from([0x82])), TypeError);
});
test('decodes only the bytes in a typed-array subview', () => {
  const bytes = Uint8Array.from([0x82, 0x82, 0xa0, 0x82]);
  assert.equal(decodeShader(bytes.subarray(1, 3)), 'あ');
});
