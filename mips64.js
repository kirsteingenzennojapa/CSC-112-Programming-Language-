"use strict";

const INSTRUCTION_SET = "MIPS64 Release 2";

function register(value) {
  const match = /^r(\d{1,2})$/i.exec(value.trim());
  if (!match) throw new Error(`expected a register such as r5, got "${value}"`);
  const number = Number(match[1]);
  if (number > 31) throw new Error(`register r${number} is outside r0-r31`);
  return number;
}

function integer(value, minimum, maximum, description) {
  if (!/^-?\d+$/.test(value.trim())) throw new Error(`${description} must be an integer`);
  const number = Number(value);
  if (!Number.isSafeInteger(number) || number < minimum || number > maximum) {
    throw new Error(`${description} must be between ${minimum} and ${maximum}`);
  }
  return number;
}

function operands(text, count) {
  const values = text.split(",").map(value => value.trim());
  if (values.length !== count || values.some(value => !value)) {
    throw new Error(`expected ${count} operands`);
  }
  return values;
}

function iType(opcode, rs, rt, immediate) {
  return (BigInt(opcode) << 26n)
    | (BigInt(rs) << 21n)
    | (BigInt(rt) << 16n)
    | (BigInt(immediate) & 0xffffn);
}

function rType(rs, rt, rd, shift, functionCode) {
  return (BigInt(rs) << 21n)
    | (BigInt(rt) << 16n)
    | (BigInt(rd) << 11n)
    | (BigInt(shift) << 6n)
    | BigInt(functionCode);
}

function encodeInstruction(instruction) {
  const match = /^([a-z][a-z0-9]*)\s*(.*)$/i.exec(instruction.trim());
  if (!match) throw new Error("not a MIPS64 instruction");
  const mnemonic = match[1].toLowerCase();
  const operandText = match[2].trim();

  if (mnemonic === "syscall") {
    if (operandText) throw new Error("syscall takes no operands in this runtime convention");
    return 0x0000000cn;
  }

  if (mnemonic === "lui") {
    const [rtText, immediateText] = operands(operandText, 2);
    const immediate = integer(immediateText, 0, 65535, "lui immediate");
    return iType(0x0f, 0, register(rtText), immediate);
  }

  if (mnemonic === "daddiu" || mnemonic === "ori") {
    const [rtText, rsText, immediateText] = operands(operandText, 3);
    const immediate = integer(
      immediateText,
      mnemonic === "ori" ? 0 : -32768,
      65535,
      `${mnemonic} immediate`,
    );
    if (mnemonic === "daddiu" && immediate > 32767) {
      throw new Error("daddiu immediate must be between -32768 and 32767");
    }
    return iType(mnemonic === "daddiu" ? 0x19 : 0x0d,
      register(rsText), register(rtText), immediate);
  }

  if (mnemonic === "ld" || mnemonic === "sd" || mnemonic === "lb"
    || mnemonic === "lbu" || mnemonic === "sb") {
    const [rtText, addressText] = operands(operandText, 2);
    const address = /^(-?\d+)\((r\d{1,2})\)$/i.exec(addressText);
    if (!address) throw new Error("memory operand must use offset(rN) form");
    const immediate = integer(address[1], -32768, 32767, `${mnemonic} offset`);
    const opcode = { ld: 0x37, sd: 0x3f, lb: 0x20, lbu: 0x24, sb: 0x28 }[mnemonic];
    return iType(opcode, register(address[2]), register(rtText), immediate);
  }

  if (mnemonic === "daddu" || mnemonic === "dsubu") {
    const [rdText, rsText, rtText] = operands(operandText, 3);
    return rType(register(rsText), register(rtText), register(rdText), 0,
      mnemonic === "daddu" ? 0x2d : 0x2f);
  }

  if (mnemonic === "dmult" || mnemonic === "ddiv") {
    const [rsText, rtText] = operands(operandText, 2);
    return rType(register(rsText), register(rtText), 0, 0,
      mnemonic === "dmult" ? 0x1c : 0x1e);
  }

  if (mnemonic === "mflo") {
    const [rdText] = operands(operandText, 1);
    return rType(0, 0, register(rdText), 0, 0x12);
  }

  if (mnemonic === "dsll") {
    const [rdText, rtText, shiftText] = operands(operandText, 3);
    const shift = integer(shiftText, 0, 31, "dsll shift amount");
    return rType(0, register(rtText), register(rdText), shift, 0x38);
  }

  throw new Error(`${mnemonic} is not supported by the ${INSTRUCTION_SET} encoder`);
}

function encodeProgram(assembly) {
  const rows = [];
  for (const rawLine of assembly.split(/\r?\n/)) {
    let instruction = rawLine.replace(/#.*/, "").trim();
    if (!instruction) continue;
    const labelIndex = instruction.indexOf(":");
    if (labelIndex >= 0) instruction = instruction.slice(labelIndex + 1).trim();
    if (!instruction || instruction.startsWith(".")) continue;

    try {
      const word = encodeInstruction(instruction);
      rows.push({
        instruction,
        binary: word.toString(2).padStart(32, "0"),
        hex: word.toString(16).toUpperCase().padStart(8, "0"),
        decimal: word.toString(10),
      });
    } catch (error) {
      rows.push({ instruction, error: error.message });
    }
  }
  return rows;
}

module.exports = { INSTRUCTION_SET, encodeInstruction, encodeProgram };
