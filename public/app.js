const editor = document.getElementById("sourceEditor");
const highlighted = document.getElementById("highlighted");
const lineNumbers = document.getElementById("lineNumbers");
const resultOutput = document.getElementById("resultOutput");
const executionStatus = document.getElementById("executionStatus");
const runButton = document.getElementById("runButton");
const stopButton = document.getElementById("stopButton");
const runText = document.getElementById("runText");
let activeTab = "output";
let activeController = null;
let lastResult = null;

const defaultSource = 'begin\n  show "Hello, PlainTalk!" .\nend\n';
editor.value = localStorage.getItem("plaintalk-source") || defaultSource;

function escapeHtml(value) {
  return value.replace(/[&<>"']/g, c => ({ "&":"&amp;", "<":"&lt;", ">":"&gt;", '"':"&quot;", "'":"&#039;" }[c]));
}

function highlightSource(source) {
  const pattern = /("[^"\n]*"|'[^'\n]'|\b(?:begin|end|int|char|set|to|show)\b|\b\d+\b|[+\-*\/().])/g;
  let html = "";
  let lastIndex = 0;
  for (const match of source.matchAll(pattern)) {
    html += escapeHtml(source.slice(lastIndex, match.index));
    const token = match[0];
    let className = "punctuation";
    if (/^"/.test(token)) className = "string";
    else if (/^'/ .test(token)) className = "character";
    else if (/^(begin|end|int|char|set|to|show)$/.test(token)) className = "keyword";
    else if (/^\d+$/.test(token)) className = "number";
    html += `<span class="${className}">${escapeHtml(token)}</span>`;
    lastIndex = match.index + token.length;
  }
  html += escapeHtml(source.slice(lastIndex));
  return html + "\n";
}

function updateEditor() {
  highlighted.innerHTML = highlightSource(editor.value);
  const count = editor.value.split("\n").length;
  lineNumbers.textContent = Array.from({ length: count }, (_, i) => i + 1).join("\n");
  localStorage.setItem("plaintalk-source", editor.value);
  updateCursor();
}

function updateCursor() {
  const before = editor.value.slice(0, editor.selectionStart);
  const lines = before.split("\n");
  document.getElementById("cursorStatus").textContent = `Ln ${lines.length}, Col ${lines[lines.length - 1].length + 1}`;
}

editor.addEventListener("input", updateEditor);
editor.addEventListener("keyup", updateCursor);
editor.addEventListener("click", updateCursor);
editor.addEventListener("scroll", () => {
  highlighted.scrollTop = editor.scrollTop;
  highlighted.scrollLeft = editor.scrollLeft;
  lineNumbers.scrollTop = editor.scrollTop;
});
editor.addEventListener("keydown", event => {
  if (event.key === "Tab") {
    event.preventDefault();
    const start = editor.selectionStart;
    editor.setRangeText("  ", start, editor.selectionEnd, "end");
    updateEditor();
  }
});

function setStatus(text, state = "") {
  executionStatus.textContent = text;
  executionStatus.className = `execution-status ${state}`;
}

function renderResult() {
  if (!lastResult) return;
  if (activeTab === "output") {
    let html = "";
    if (lastResult.stdout) html += `<span class="output-success">${escapeHtml(lastResult.stdout)}</span>`;
    if (lastResult.stderr) html += `<span class="output-error">${escapeHtml(lastResult.stderr)}</span>`;
    if (!html) html = lastResult.status === "success"
      ? '<span class="output-success">Program completed successfully.</span>'
      : '<span class="output-error">No output was produced.</span>';
    resultOutput.innerHTML = html;
  } else if (activeTab === "number") {
    const lines = (lastResult.stdout || "").trim().split(/\r?\n/).filter(Boolean);
    const rows = lines.map(line => {
      const value = /^-?\d+$/.test(line.trim()) ? BigInt(line.trim()) : null;
      if (value === null) return null;
      const unsigned = value < 0n ? (1n << 32n) + value : value;
      return {
        decimal: value.toString(10),
        hex: (unsigned & 0xffffffffn).toString(16).toUpperCase().padStart(8, "0"),
        binary: (unsigned & 0xffffffffn).toString(2).padStart(32, "0"),
      };
    }).filter(Boolean);

    if (!rows.length) {
      resultOutput.innerHTML = '<div class="empty-state"><strong>No numeric output</strong><span>Run a program that shows integer or character values.</span></div>';
    } else {
      resultOutput.innerHTML =
        '<table class="number-table"><thead><tr><th>Binary</th><th>Hexadecimal</th><th>Decimal</th></tr></thead><tbody>' +
        rows.map(row => `<tr><td>${row.binary}</td><td>${row.hex}</td><td>${row.decimal}</td></tr>`).join("") +
        "</tbody></table>";
    }
  } else {
    resultOutput.textContent = lastResult.mips || "MIPS64 has no translation for this program.";
  }
}

async function runProgram() {
  if (activeController) activeController.abort();
  activeController = new AbortController();
  runButton.disabled = true;
  runText.textContent = "Running";
  setStatus("Executing...");
  stopButton.disabled = false;
  activeTab = "output";
  document.querySelectorAll(".tab").forEach(tab => tab.classList.toggle("active", tab.dataset.tab === "output"));
  resultOutput.innerHTML = '<div class="empty-state"><strong>Running PlainTalk...</strong><span>Compiling through the interpreter pipeline.</span></div>';
  try {
    const apiBase = window.PLAINTALK_API_BASE || "";
    const response = await fetch(`${apiBase}/api/run`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ source: editor.value }),
      signal: activeController.signal,
    });
    if (response.status === 503) {
      throw new Error("Execution backend is not connected. Deploy the Docker backend, then set PLAINTALK_API_BASE.");
    }
    const data = await response.json();
    if (!response.ok) throw new Error(data.error || "Execution request failed.");
    lastResult = data;
    renderResult();
    setStatus(data.status === "success" ? "Completed successfully" : data.status === "timeout" ? "Execution timed out" : "Execution failed", data.status);
  } catch (error) {
    if (error.name !== "AbortError") {
      resultOutput.innerHTML = `<span class="output-error">${escapeHtml(error.message)}</span>`;
      setStatus("Execution failed", "error");
    }
  } finally {
    runButton.disabled = false;
    runText.textContent = "Run";
    stopButton.disabled = true;
  }
}

document.getElementById("runButton").addEventListener("click", runProgram);
document.addEventListener("keydown", event => { if (event.key === "F5") { event.preventDefault(); runProgram(); } });
document.getElementById("stopButton").addEventListener("click", () => {
  if (activeController) activeController.abort();
  activeController = null;
  setStatus("Stopped", "error");
  stopButton.disabled = true;
});
document.getElementById("clearOutput").addEventListener("click", () => {
  lastResult = null;
  resultOutput.innerHTML = '<div class="empty-state"><div class="empty-icon">▶</div><strong>Output cleared</strong><span>Run the program again to see results.</span></div>';
  setStatus("Ready");
});
document.getElementById("clearEditor").addEventListener("click", () => { editor.value = ""; updateEditor(); editor.focus(); });
document.getElementById("resetEditor").addEventListener("click", () => { editor.value = defaultSource; updateEditor(); editor.focus(); });

document.querySelectorAll(".tab").forEach(tab => tab.addEventListener("click", () => {
  if (tab.disabled) return;
  activeTab = tab.dataset.tab;
  document.querySelectorAll(".tab").forEach(item => item.classList.toggle("active", item === tab));
  document.getElementById("resultLabel").textContent =
    activeTab === "output" ? "Program output"
      : activeTab === "number" ? "=== MACHINE CODE TRANSLATION ==="
      : "MIPS64";
  renderResult();
}));

const themeButton = document.getElementById("themeButton");
function applyTheme(theme) {
  document.body.classList.toggle("light", theme === "light");
  document.getElementById("themeIcon").textContent = theme === "light" ? "☀" : "◐";
  localStorage.setItem("plaintalk-theme", theme);
}
applyTheme(localStorage.getItem("plaintalk-theme") || "dark");
themeButton.addEventListener("click", () => applyTheme(document.body.classList.contains("light") ? "dark" : "light"));

const tutorialSections = {
  intro: `<h3>Introduction</h3><p>PlainTalk is a small language where every statement ends with a period (<b>.</b>). Programs start with <code>begin</code> and end with <code>end</code>.</p><pre>begin\n  show "Hello!" .\nend</pre>`,
  structure: `<h3>Program structure</h3><p>Declarations and statements appear between <code>begin</code> and <code>end</code>.</p><pre>begin\n  int x .\n  set x to 10 .\n  show x .\nend</pre>`,
  variables: `<h3>Variables</h3><p>PlainTalk supports integer and character variables. Assignments use <code>set NAME to expression .</code></p><pre>int score .\nset score to 5 * 4 .\nchar grade .\nset grade to 'A' .</pre>`,
  errors: `<h3>Common errors</h3><ul><li>End statements with a period.</li><li>Declare variables before using them.</li><li>Initialize a variable before reading it.</li><li>Assign character literals only to <code>char</code> variables.</li></ul>`
};
function showTutorial(section = "intro") {
  document.querySelectorAll(".tutorial-nav").forEach(button => button.classList.toggle("active", button.dataset.section === section));
  document.getElementById("tutorialContent").innerHTML = tutorialSections[section];
}
document.getElementById("examplesButton").addEventListener("click", () => {
  fetch("/api/examples").then(r => r.json()).then(examples => {
    showTutorial("intro");
    const content = document.getElementById("tutorialContent");
    content.innerHTML += "<h3>Complete examples</h3>" + examples.map(example =>
      `<div class="example-card"><strong>${escapeHtml(example.title)}</strong><p>${escapeHtml(example.description)}</p><pre>${escapeHtml(example.source)}</pre><button type="button" data-example="${example.id}">Load example</button></div>`
    ).join("");
    content.querySelectorAll("[data-example]").forEach(button => button.addEventListener("click", () => {
      const example = examples.find(item => item.id === button.dataset.example);
      editor.value = example.source;
      updateEditor();
      document.getElementById("examplesDialog").close();
      editor.focus();
    }));
  });
  document.getElementById("examplesDialog").showModal();
});
document.querySelectorAll(".tutorial-nav").forEach(button => button.addEventListener("click", () => showTutorial(button.dataset.section)));
document.getElementById("aboutButton").addEventListener("click", () => document.getElementById("aboutDialog").showModal());
document.querySelectorAll(".dialog-close").forEach(button => button.addEventListener("click", () => document.getElementById(button.dataset.close).close()));
updateEditor();
