"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const { encodeInstruction, encodeProgram, INSTRUCTION_SET } = require("../mips64");

test("encodes MIPS64 Release 2 instruction fields", () => {
  assert.equal(INSTRUCTION_SET, "MIPS64 Release 2");
  assert.equal(encodeInstruction("lui r28,4097"), 0x3c1c1001n);
  assert.equal(encodeInstruction("daddiu r1,r0,10"), 0x6401000an);
  assert.equal(encodeInstruction("daddiu r1,r0,-1"), 0x6401ffffn);
  assert.equal(encodeInstruction("ori r1,r2,65535"), 0x3441ffffn);
  assert.equal(encodeInstruction("daddu r1,r2,r3"), 0x0043082dn);
  assert.equal(encodeInstruction("dsubu r1,r2,r3"), 0x0043082fn);
  assert.equal(encodeInstruction("dsll r1,r2,3"), 0x000208f8n);
  assert.equal(encodeInstruction("ld r5,8(r28)"), 0xdf850008n);
  assert.equal(encodeInstruction("ld r5,-8(r28)"), 0xdf85fff8n);
  assert.equal(encodeInstruction("lb r5,0(r28)"), 0x83850000n);
  assert.equal(encodeInstruction("lbu r5,0(r28)"), 0x93850000n);
  assert.equal(encodeInstruction("sb r5,0(r28)"), 0xa3850000n);
  assert.equal(encodeInstruction("sd r5,0(r28)"), 0xff850000n);
  assert.equal(encodeInstruction("sd r5,8(r28)"), 0xff850008n);
  assert.equal(encodeInstruction("sd r5,16(r28)"), 0xff850010n);
  assert.equal(encodeInstruction("sd r5,0(r4)"), 0xfc850000n);
  assert.equal(encodeInstruction("dmult r5,r6"), 0x00a6001cn);
  assert.equal(encodeInstruction("ddiv r5,r6"), 0x00a6001en);
  assert.equal(encodeInstruction("mflo r5"), 0x00002812n);
  assert.equal(encodeInstruction("syscall"), 0x0000000cn);
});

test("machine-code rows omit directives and stay aligned with instructions", () => {
  const rows = encodeProgram(".data 0x10010000\nx: .dword 0\n.code\nlui r28,4097\ndaddiu r1,r0,10\nsyscall\n");
  assert.deepEqual(rows.map(row => row.hex), ["3C1C1001", "6401000A", "0000000C"]);
  assert.deepEqual(rows.map(row => row.decimal), ["1008472065", "1677787146", "12"]);
  assert.deepEqual(rows.map(row => row.binary), [
    "00111100000111000001000000000001",
    "01100100000000010000000000001010",
    "00000000000000000000000000001100",
  ]);
});

test("machine-code representations are unsigned and match the encoded instruction word", () => {
  const rows = encodeProgram("sd r5,0(r28)\nsd r5,8(r28)\nsd r5,16(r28)\n");
  assert.deepEqual(rows.map(row => row.hex), ["FF850000", "FF850008", "FF850010"]);
  assert.deepEqual(rows.map(row => row.decimal), ["4286906368", "4286906376", "4286906384"]);
  assert.deepEqual(rows.map(row => row.binary), [
    "11111111100001010000000000000000",
    "11111111100001010000000000001000",
    "11111111100001010000000000010000",
  ]);
  for (const row of rows) {
    const word = BigInt(`0x${row.hex}`);
    assert.equal(row.binary, word.toString(2).padStart(32, "0"));
    assert.equal(row.decimal, word.toString(10));
    assert.equal((word >> 26n) & 0x3fn, 0x3fn);
    assert.equal((word >> 21n) & 0x1fn, 28n);
    assert.equal((word >> 16n) & 0x1fn, 5n);
  }
  assert.equal((encodeInstruction("sd r5,0(r4)") >> 21n) & 0x1fn, 4n);
});

test("unsupported instructions report an error rather than a fabricated word", () => {
  const [row] = encodeProgram("dmul r1,r2,r3");
  assert.match(row.error, /not supported/);
  assert.equal(row.hex, undefined);
});

test("rejects immediate values that do not fit their instruction fields", () => {
  assert.throws(() => encodeInstruction("daddiu r1,r0,32768"), /between -32768 and 32767/);
  assert.throws(() => encodeInstruction("ori r1,r0,-1"), /between 0 and 65535/);
});
