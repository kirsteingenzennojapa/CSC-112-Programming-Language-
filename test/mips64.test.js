"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const { encodeInstruction, encodeProgram, INSTRUCTION_SET } = require("../mips64");

test("encodes MIPS64 Release 2 instruction fields", () => {
  assert.equal(INSTRUCTION_SET, "MIPS64 Release 2");
  assert.equal(encodeInstruction("daddiu r1,r0,10"), 0x6401000an);
  assert.equal(encodeInstruction("daddu r1,r2,r3"), 0x0043082dn);
  assert.equal(encodeInstruction("ld r5,8(r28)"), 0xdf850008n);
  assert.equal(encodeInstruction("sd r5,8(r28)"), 0xff850008n);
  assert.equal(encodeInstruction("dmult r5,r6"), 0x00a6001cn);
  assert.equal(encodeInstruction("ddiv r5,r6"), 0x00a6001en);
  assert.equal(encodeInstruction("mflo r5"), 0x00002812n);
  assert.equal(encodeInstruction("syscall"), 0x0000000cn);
});

test("machine-code rows omit directives and stay aligned with instructions", () => {
  const rows = encodeProgram(".data\nx: .dword 0\n.code\ndaddiu r1,r0,10\nsyscall\n");
  assert.deepEqual(rows.map(row => row.hex), ["6401000A", "0000000C"]);
  assert.deepEqual(rows.map(row => row.decimal), ["1677787146", "12"]);
  assert.deepEqual(rows.map(row => row.binary), [
    "01100100000000010000000000001010",
    "00000000000000000000000000001100",
  ]);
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
