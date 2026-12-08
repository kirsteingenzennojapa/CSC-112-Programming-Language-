const http = require("http");
const fs = require("fs");
const path = require("path");
const os = require("os");
const { spawnSync } = require("child_process");

const ROOT = __dirname;
const WINDOWS_PROJECT_DRIVE = "Y:";
const INTERPRETER_DIR = process.platform === "win32"
  ? `${WINDOWS_PROJECT_DRIVE}\\PlainTalk_Final`
  : path.join(ROOT, "PlainTalk_Final");
const EXECUTABLE = path.join(INTERPRETER_DIR, process.platform === "win32" ? "plaintalk.exe" : "plaintalk");
const MIPS_DIR = process.platform === "win32"
  ? `${WINDOWS_PROJECT_DRIVE}\\ASSSIGNMENT_05 MIPS 5`
  : path.join(ROOT, "ASSSIGNMENT_05 MIPS 5");
const MIPS_EXECUTABLE = path.join(MIPS_DIR, process.platform === "win32" ? "mips5.exe" : "mips5");
const PUBLIC_DIR = path.join(ROOT, "public");
const PORT = Number(process.env.PORT || 3000);
const HOST = process.env.HOST || "0.0.0.0";
const MAX_SOURCE_BYTES = 64 * 1024;
const EXECUTION_TIMEOUT_MS = 3000;

function runProcess(command, args, options = {}) {
  return spawnSync(command, args, {
    cwd: INTERPRETER_DIR,
    encoding: "utf8",
    timeout: 12000,
    maxBuffer: 2 * 1024 * 1024,
    env: process.platform === "win32" ? {
      ...process.env,
      BISON_PKGDATADIR: "Z:\\bison\\share\\bison",
      M4: "Z:\\bison\\bin\\m4.exe",
    } : process.env,
    ...options,
  });
}

function buildInterpreter() {
  if (process.platform === "win32") {
    if (!fs.existsSync("Z:\\bison")) spawnSync("subst", ["Z:", "C:\\Flex Windows"], { windowsHide: true });
    if (!fs.existsSync("Y:\\PlainTalk_Final")) spawnSync("subst", ["Y:", ROOT], { windowsHide: true });
  }
  let result = runProcess("bison", ["-d", "-Wall", "-o", "parser.tab.c", "parser.y"]);
  if (result.error || result.status !== 0) return { ok: false, error: result.error?.message || result.stderr || result.stdout };

  result = runProcess("flex", process.platform === "win32"
    ? ["scanner.l"]
    : ["-o", "lex.yy.c", "scanner.l"]);
  if (result.error || result.status !== 0) return { ok: false, error: result.error?.message || result.stderr || result.stdout };

  result = runProcess("gcc", ["-Wall", "-Wextra", "-std=c11", "-D_POSIX_C_SOURCE=200809L",
    "-o", process.platform === "win32" ? "plaintalk.exe" : "plaintalk",
    "parser.tab.c", "lex.yy.c", "main.c"]);
  if (result.error || result.status !== 0) return { ok: false, error: result.error?.message || result.stderr || result.stdout };
  if (process.platform === "win32") {
    const mipsResult = spawnSync("gcc", ["-std=c11", "-o", "mips5.exe", "mips#5.c"], {
      cwd: MIPS_DIR,
      encoding: "utf8",
      timeout: 12000,
      maxBuffer: 2 * 1024 * 1024,
      windowsHide: true,
    });
    if (mipsResult.error || mipsResult.status !== 0) {
      return { ok: false, error: mipsResult.error?.message || mipsResult.stderr || mipsResult.stdout };
    }
  } else {
    const mipsResult = spawnSync("gcc", ["-std=c11", "-o", "mips5", "mips#5.c"], {
      cwd: MIPS_DIR, encoding: "utf8", timeout: 12000,
      maxBuffer: 2 * 1024 * 1024,
    });
    if (mipsResult.error || mipsResult.status !== 0) {
      return { ok: false, error: mipsResult.error?.message || mipsResult.stderr || mipsResult.stdout };
    }
  }
  return { ok: true };
}

const build = buildInterpreter();

function sendJson(response, status, value) {
  response.writeHead(status, {
    "Content-Type": "application/json; charset=utf-8",
    "Cache-Control": "no-store",
    "Access-Control-Allow-Origin": "*",
    "Access-Control-Allow-Headers": "Content-Type",
    "Access-Control-Allow-Methods": "GET,POST,OPTIONS",
  });
  response.end(JSON.stringify(value));
}

function serveStatic(response, pathname) {
  const requested = pathname === "/" ? "index.html" : pathname.replace(/^\/+/, "");
  const filePath = path.resolve(PUBLIC_DIR, requested);
  if (!filePath.startsWith(PUBLIC_DIR + path.sep)) {
    response.writeHead(403).end("Forbidden");
    return;
  }
  fs.readFile(filePath, (error, data) => {
    if (error) {
      response.writeHead(404).end("Not found");
      return;
    }
    const ext = path.extname(filePath).toLowerCase();
    const types = { ".html": "text/html", ".css": "text/css", ".js": "text/javascript", ".json": "application/json" };
    response.writeHead(200, { "Content-Type": `${types[ext] || "application/octet-stream"}; charset=utf-8` });
    response.end(data);
  });
}

function formatMipsOutput(raw) {
  const instructionPattern = /^\s*(daddiu|lui|ori|ld|sd|daddu|dsubu|dmul|ddiv)\b/;
  const instructions = raw
    .split(/\r?\n/)
    .map(line => line.trim())
    .filter(line => instructionPattern.test(line));
  return instructions.length ? `.code\n${instructions.join("\n")}` : "No MIPS64 transformation.";
}

function executeSource(source) {
  if (!build.ok) {
    return { status: "error", exitCode: null, stdout: "", stderr: `Interpreter build failed: ${build.error}`, tokens: "", ast: "", mips: null };
  }
  const tempDir = fs.mkdtempSync(path.join(os.tmpdir(), "plaintalk-"));
  const sourcePath = path.join(tempDir, "program.pt");
  fs.writeFileSync(sourcePath, source, "utf8");

  try {
    const run = spawnSync(EXECUTABLE, [sourcePath], {
      cwd: tempDir,
      encoding: "utf8",
      timeout: EXECUTION_TIMEOUT_MS,
      maxBuffer: 1024 * 1024,
      windowsHide: true,
    });
    const tokens = spawnSync(EXECUTABLE, ["--tokens", sourcePath], {
      cwd: tempDir, encoding: "utf8", timeout: EXECUTION_TIMEOUT_MS,
      maxBuffer: 1024 * 1024, windowsHide: true,
    });
    const ast = spawnSync(EXECUTABLE, ["--ast", sourcePath], {
      cwd: tempDir, encoding: "utf8", timeout: EXECUTION_TIMEOUT_MS,
      maxBuffer: 1024 * 1024, windowsHide: true,
    });
    const cSource = source
      .replace(/\bbegin\b/g, "")
      .replace(/\bend\b/g, "")
      .replace(/\bint\s+([A-Za-z][A-Za-z0-9]*)\s*\./g, "int $1;")
      .replace(/\bset\s+([A-Za-z][A-Za-z0-9]*)\s+to\s+(.+?)\s*\./g, "$1 = $2;")
      .replace(/\bshow\b[^.\n]*\./g, "")
      .replace(/\bchar\b[^.\n]*\./g, "")
      .replace(/^[\s;]+$/gm, "");
    const mipsSourcePath = path.join(tempDir, "program.c");
    fs.writeFileSync(mipsSourcePath, cSource, "utf8");
    const mips = fs.existsSync(MIPS_EXECUTABLE)
      ? spawnSync(MIPS_EXECUTABLE, [mipsSourcePath], {
          cwd: tempDir, encoding: "utf8", timeout: EXECUTION_TIMEOUT_MS,
          maxBuffer: 1024 * 1024, windowsHide: true,
        })
      : null;
    const mipsText = mips
      ? formatMipsOutput(((mips.stdout || "") + (mips.stderr ? `\n${mips.stderr}` : "")).trim())
      : "MIPS64 translator is unavailable.";

    const timedOut = run.error && run.error.code === "ETIMEDOUT";
    const stderrParts = [run.stderr];
    if (timedOut) stderrParts.push(`Execution timed out after ${EXECUTION_TIMEOUT_MS} ms.`);

    return {
      status: timedOut ? "timeout" : (run.status === 0 ? "success" : "error"),
      exitCode: run.status,
      stdout: run.stdout || "",
      stderr: stderrParts.filter(Boolean).join("\n").trim(),
      tokens: tokens.status === 0 ? (tokens.stdout || "") : (tokens.stderr || "").trim(),
      ast: ast.status === 0 ? (ast.stdout || "") : (ast.stderr || "").trim(),
      mips: mipsText,
    };
  } finally {
    fs.rmSync(tempDir, { recursive: true, force: true });
  }
}

const EXAMPLES = [
  { id: "hello", title: "Hello World", description: "The smallest PlainTalk program.", source: 'begin\n  show "Hello, PlainTalk!" .\nend\n' },
  { id: "arithmetic", title: "Arithmetic", description: "Declarations, assignment, and precedence.", source: 'begin\n  int x .\n  int y .\n  set x to 2 + 3 * 4 .\n  set y to (x - 4) / 2 .\n  show x .\n  show y .\nend\n' },
  { id: "character", title: "Character", description: "Declare, assign, and show a character.", source: "begin\n  char initial .\n  set initial to 'K' .\n  show initial .\nend\n" },
];

const server = http.createServer((request, response) => {
  const url = new URL(request.url, `http://${request.headers.host || "localhost"}`);
  if (request.method === "OPTIONS") {
    response.writeHead(204, {
      "Access-Control-Allow-Origin": "*",
      "Access-Control-Allow-Headers": "Content-Type",
      "Access-Control-Allow-Methods": "GET,POST,OPTIONS",
    });
    response.end();
    return;
  }

  if (request.method === "GET" && url.pathname === "/api/health") {
    sendJson(response, build.ok ? 200 : 503, { ok: build.ok, interpreter: "PlainTalk C/Flex/Bison", buildError: build.ok ? null : build.error });
    return;
  }
  if (request.method === "GET" && url.pathname === "/api/examples") {
    sendJson(response, 200, EXAMPLES);
    return;
  }
  if (request.method === "POST" && url.pathname === "/api/run") {
    let body = "";
    request.setEncoding("utf8");
    request.on("data", chunk => {
      body += chunk;
      if (Buffer.byteLength(body, "utf8") > MAX_SOURCE_BYTES) {
        request.destroy();
      }
    });
    request.on("aborted", () => sendJson(response, 413, { error: "Source exceeds the 64 KB limit." }));
    request.on("end", () => {
      if (response.writableEnded) return;
      let payload;
      try { payload = JSON.parse(body); } catch { sendJson(response, 400, { error: "Invalid JSON request." }); return; }
      if (typeof payload.source !== "string") { sendJson(response, 400, { error: "A source string is required." }); return; }
      if (Buffer.byteLength(payload.source, "utf8") > MAX_SOURCE_BYTES) { sendJson(response, 413, { error: "Source exceeds the 64 KB limit." }); return; }
      sendJson(response, 200, executeSource(payload.source));
    });
    return;
  }
  serveStatic(response, url.pathname);
});

server.listen(PORT, HOST, () => {
  console.log(`PlainTalk IDE listening on http://${HOST}:${PORT}`);
  if (!build.ok) console.error(build.error);
});
