const $ = id => document.getElementById(id);

const editor = $("sourceEditor");
const inputEditor = $("inputEditor");

let currentTab = "output";
let bytecodeRadix = "bin";
let running = false;
let sections = {};
let fullLog = "";
let dirty = false;

const examples = {
    demo: {
        source: `{
    x, y : #;
    z : @;
    flag : &;

    ! Example program !

    x as 101B;
    y as 17O;
    z as 1.25E+2;
    flag as x LT y;

    if flag then
        write(x, y, z)
    else
        write(flag);
}`,
        input: ""
    },

    rectangle: {
        source: `{
    a,b,p,s : #;
    diagonalSquared : #;
    ratio : @;

    read(a,b);

    s as a mult b;
    p as 2 mult (a plus b);
    diagonalSquared as a mult a plus b mult b;
    ratio as a mult 1.0 div b;

    write(s,p,diagonalSquared,ratio);
}`,
        input: "6 4"
    },

    factorial: {
        source: `{
    n,i,f : #;

    read(n);
    f as 1;

    for i as 1 to n do
        f as f mult i;

    write(f);
}`,
        input: "5"
    },

    gcd: {
        source: `{
    a,b,steps : #;

    read(a,b);
    steps as 0;

    while a NE b do
        steps as steps plus 1:
        if a GT b then
            a as a min b
        else
            b as b min a;

    write(a,steps);
}`,
        input: "48 18"
    },

    leap: {
        source: `{
    year : #;
    leap : &;

    read(year);

    leap as (year div 400 mult 400 EQ year) or ((year div 4 mult 4 EQ year) and (year div 100 mult 100 NE year));

    write(leap);
}`,
        input: "2000"
    },

    sensor: {
        source: `{
    low,high : #;
    scale,reading : @;
    valid : &;

    low as 101B plus 17O;
    high as 64H;
    scale as 1.25E-1;
    reading as 320D mult scale;

    valid as (reading GE low) and (reading LE high);

    write(reading,valid);
}`,
        input: ""
    },

    error: {
        source: `{
    x,y : #;

    x as 10;
    y as 0;

    write(x div y);
}`,
        input: ""
    }
};

function status(text) {
    $("statusText").textContent = text;
}

function updateEditor() {
    const lines = editor.value.split("\n").length;

    $("lineNumbers").textContent = Array.from(
        { length: lines },
        (_, index) => index + 1
    ).join("\n");

    const before = editor.value.slice(
        0, editor.selectionStart
    );

    const parts = before.split("\n");

    $("cursorPosition").textContent =
        `Строка ${parts.length}, ` +
        `столбец ${parts.at(-1).length + 1}`;

    $("lineNumbers").scrollTop = editor.scrollTop;
}

function resetStages() {
    document.querySelectorAll(".stage").forEach(stage => {
        stage.classList.remove("success", "failed");
    });
}

function stage(id, state) {
    $(id).classList.remove("success", "failed");

    if (state) {
        $(id).classList.add(state);
    }
}

function diagnostics(text, error = false) {
    $("diagnostics").textContent =
        text || "Нет сообщений.";

    $("diagnostics").classList.toggle("error", error);

    $("errorCount").textContent =
        error ? "Обнаружена ошибка" : "0 ошибок";
}

function clearResults() {
    sections = {};
    fullLog = "";

    resetStages();
    diagnostics("");
    renderTab();
}

function setSource(source, name, input = "") {
    editor.value = source;
    inputEditor.value = input;

    $("fileName").textContent = name;

    dirty = false;

    updateEditor();
    clearResults();
}

function canReplace() {
    return !dirty || window.confirm(
        "Несохранённые изменения будут потеряны. Продолжить?"
    );
}

editor.addEventListener("input", () => {
    dirty = true;
    updateEditor();

    if (!running) {
        clearResults();
        status("Исходный код изменён");
    }
});

editor.addEventListener("click", updateEditor);
editor.addEventListener("keyup", updateEditor);
editor.addEventListener("select", updateEditor);

editor.addEventListener("scroll", () => {
    $("lineNumbers").scrollTop = editor.scrollTop;
});

editor.addEventListener("keydown", event => {
    if (event.key === "Tab") {
        event.preventDefault();

        editor.setRangeText(
            "    ",
            editor.selectionStart,
            editor.selectionEnd,
            "end"
        );

        editor.dispatchEvent(new Event("input"));
    }
});

function parseOutput(stdout) {
    const result = {};

    const headings = {
        "TW - Keywords:": "tw",
        "TL - Separators:": "tl",
        "TN - Numbers:": "tn",
        "TI - Identifiers:": "ti",
        "TOKENS:": "tokens",
        "SYMBOL TABLE:": "symbols",
        "POLIZ:": "poliz",
        "MACHINE CODE:": "bytecode",
        "PROGRAM EXECUTION:": "output",
        "EXECUTION TRACE:": "trace",
        "FINAL VARIABLE VALUES:": "memory"
    };

    let active = null;

    // Ignore the source echo, which can contain arbitrary comments.
    const normalized = stdout.replace(/\r\n/g, "\n");
    const start = normalized.lastIndexOf("\nTW - Keywords:\n");

    const body = start >= 0
        ? normalized.slice(start + 1)
        : normalized;

    for (const raw of body.split("\n")) {
        const line = raw.trim();

        if (Object.hasOwn(headings, line)) {
            active = headings[line];
            result[active] = [];
            continue;
        }

        if (
            /^(Lexical|Syntax|Semantic) analysis /.test(line) ||
            /^POLIZ generation /.test(line) ||
            /^Bytecode generation /.test(line) ||
            /^Analysis completed /.test(line) ||
            /^Program execution /.test(line) ||
            /^Executed instructions:/.test(line) ||
            /^All implemented /.test(line)
        ) {
            active = null;
            continue;
        }

        if (active && line) {
            result[active].push(raw);
        }
    }

    return result;
}

function createTable(headers, rows) {
    const table = document.createElement("table");
    const head = document.createElement("thead");
    const body = document.createElement("tbody");

    const headerRow = document.createElement("tr");

    for (const header of headers) {
        const cell = document.createElement("th");
        cell.textContent = header;
        headerRow.appendChild(cell);
    }

    head.appendChild(headerRow);

    for (const row of rows) {
        const tr = document.createElement("tr");

        for (const value of row) {
            const cell = document.createElement("td");
            cell.textContent = value;
            tr.appendChild(cell);
        }

        body.appendChild(tr);
    }

    table.append(head, body);

    return table;
}

function renderTab() {
    const container = $("resultContent");
    container.replaceChildren();

    const lines = sections[currentTab] || [];

    if (currentTab === "log") {
        const pre = document.createElement("pre");
        pre.textContent = fullLog || "Журнал пока пуст.";
        container.appendChild(pre);
        return;
    }

    if (!lines.length) {
        const empty = document.createElement("div");
        empty.className = "empty-state";
        empty.textContent = "Нет данных для отображения.";
        container.appendChild(empty);
        return;
    }

    if (["tw", "tl", "tn", "ti"].includes(currentTab)) {
        const rows = lines.map(line => {
            const match = line.match(/^\s*(\d+)\.\s*(.*)$/);

            return match
                ? [match[1], match[2]]
                : ["", line];
        });

        container.appendChild(
            createTable(["№", "Значение"], rows)
        );

        return;
    }

    if (currentTab === "tokens") {
        const rows = lines.map(line => {
            const match = line.match(
                /^\((\d+),(\d+)\)\s+(.*?)\s+\[(\d+):(\d+)\]$/
            );

            return match
                ? [
                    match[1],
                    match[2],
                    match[3],
                    match[4],
                    match[5]
                ]
                : ["", "", line, "", ""];
        });

        container.appendChild(createTable(
            ["Таблица", "Индекс", "Лексема", "Строка", "Столбец"],
            rows
        ));

        return;
    }

    if (currentTab === "poliz") {
        const rows = lines.map(line => {
            const match = line.match(/^\s*(\d+)\s*\|\s*(.*)$/);

            return match
                ? [match[1], match[2]]
                : ["", line];
        });

        container.appendChild(
            createTable(["Адрес", "Инструкция"], rows)
        );

        return;
    }

    if (currentTab === "bytecode") {
        const parsed = lines.map(line => {
            const match = line.match(
                /^\s*(\d+)\s*\|\s*(\d+)\s*\|\s*(.*?)\s*\|\s*([01 ]+)$/
            );
            if (!match) return null;
            const bits = match[4].trim().split(/\s+/);
            if (!bits.every(value => /^[01]{8}$/.test(value)))
                return null;
            return {
                index: match[1],
                offset: match[2],
                operation: match[3],
                bytes: bits.map(value => parseInt(value, 2))
            };
        }).filter(Boolean);

        if (!parsed.length) {
            container.textContent = "Двоичный код недоступен.";
            return;
        }

        const controls = document.createElement("div");
        controls.className = "trace-controls";

        const toggle = document.createElement("button");
        toggle.textContent = bytecodeRadix === "bin"
            ? "Показать HEX" : "Показать BIN";
        toggle.addEventListener("click", () => {
            bytecodeRadix = bytecodeRadix === "bin" ? "hex" : "bin";
            renderTab();
        });

        const save = document.createElement("button");
        save.textContent = "Сохранить .bin";
        save.addEventListener("click", async () => {
            const bytes = parsed.flatMap(entry => entry.bytes);
            try {
                const saved = await window.compilerAPI.saveBytecode(bytes);
                if (saved) status("Сохранено: " + saved);
            } catch (error) {
                diagnostics(error.message, true);
            }
        });

        const hint = document.createElement("span");
        hint.className = "bytecode-hint";
        hint.textContent =
            "Байт-код учебной виртуальной машины, не x86.";

        controls.append(toggle, save, hint);
        container.appendChild(controls);

        const rows = parsed.map(entry => [
            entry.index,
            entry.offset,
            entry.operation,
            entry.bytes.map(byte => bytecodeRadix === "bin"
                ? byte.toString(2).padStart(8, "0")
                : byte.toString(16).toUpperCase().padStart(2, "0")
            ).join(" ")
        ]);

        container.appendChild(createTable(
            ["№ ПОЛИЗа", "Смещение", "Команда",
             bytecodeRadix === "bin" ? "Двоичный код" : "HEX"],
            rows
        ));
        return;
    }

    if (currentTab === "symbols") {
        const rows = lines.map(line =>
            line.split("|").map(value => value.trim())
        );

        container.appendChild(createTable(
            ["Идентификатор", "Тип", "Инициализация"],
            rows
        ));

        return;
    }

    if (currentTab === "trace") {
        renderExecutionTrace(container, lines);
        return;
    }

    if (currentTab === "memory") {
        const rows = lines.map(line => {
            const position = line.indexOf("=");

            return position >= 0
                ? [
                    line.slice(0, position).trim(),
                    line.slice(position + 1).trim()
                ]
                : ["", line];
        });

        container.appendChild(
            createTable(["Переменная", "Значение"], rows)
        );

        return;
    }

    const pre = document.createElement("pre");
    pre.textContent = lines.join("\n");
    container.appendChild(pre);
}

function selectTab(name) {
    currentTab = name;

    document.querySelectorAll("[data-tab]").forEach(button => {
        button.classList.toggle(
            "active", button.dataset.tab === name
        );
    });

    renderTab();
}

$("tabs").addEventListener("click", event => {
    const button = event.target.closest("[data-tab]");

    if (button) {
        selectTab(button.dataset.tab);
    }
});

function setRunning(value) {
    running = value;

    for (const id of [
        "runButton",
        "analyzeButton",
        "newButton",
        "openButton",
        "saveButton",
        "exampleSelect"
    ]) {
        $(id).disabled = value;
    }

    $("stopButton").disabled = !value;

    editor.readOnly = value;
    inputEditor.readOnly = value;
}

async function execute(analyzeOnly) {
    if (running) {
        return;
    }

    clearResults();
    setRunning(true);

    status(analyzeOnly
        ? "Выполняется анализ..."
        : "Выполняется программа..."
    );

    try {
        const result = await window.compilerAPI.run(
            editor.value,
            inputEditor.value,
            analyzeOnly
        );

        fullLog = result.stdout;

        if (result.stderr) {
            fullLog += "\n" + result.stderr;
        }

        sections = parseOutput(result.stdout);

        // Exit codes are defined by the C++ compiler:
        // 0 success, 1 lexical, 2 syntax,
        // 3 semantic, 4 runtime.
        const code = result.code;

        if (!result.stopped && [0, 1, 2, 3, 4].includes(code)) {
            stage("stageLexer", code === 1
                ? "failed" : "success");

            if (code !== 1) {
                stage("stageParser", code === 2
                    ? "failed" : "success");
            }

            if ([0, 3, 4].includes(code)) {
                stage("stageSemantic", code === 3
                    ? "failed" : "success");
            }

            if ([0, 4].includes(code)) {
                stage("stagePoliz", "success");
            }

            if (!analyzeOnly && [0, 4].includes(code)) {
                stage("stageRuntime", code === 4
                    ? "failed" : "success");
            }
        }

        if (result.stopped) {
            diagnostics(result.stopReason, true);
            status("Выполнение остановлено");
            selectTab("log");
        } else if (code === 0) {
            diagnostics("");

            status(analyzeOnly
                ? "Анализ успешно завершён"
                : "Программа успешно выполнена"
            );

            selectTab(analyzeOnly ? "poliz" : "output");
        } else {
            diagnostics(
                result.stderr ||
                `Compiler exit code: ${code}`,
                true
            );

            status("Обнаружена ошибка");
            selectTab("log");
        }
    } catch (error) {
        diagnostics(error.message, true);
        status("Не удалось запустить компилятор");
    } finally {
        setRunning(false);
    }
}

$("runButton").addEventListener("click", () => {
    execute(false);
});

$("analyzeButton").addEventListener("click", () => {
    execute(true);
});

$("stopButton").addEventListener("click", async () => {
    try {
        await window.compilerAPI.stop();
    } catch (error) {
        diagnostics(error.message, true);
    }
});

$("newButton").addEventListener("click", () => {
    if (canReplace()) {
        setSource("{\n    \n}", "program.txt");
        status("Создана новая программа");
    }
});

$("openButton").addEventListener("click", async () => {
    if (!canReplace()) {
        return;
    }

    try {
        const file = await window.compilerAPI.openFile();

        if (file) {
            setSource(file.content, file.name);
            status("Файл открыт");
        }
    } catch (error) {
        diagnostics(error.message, true);
    }
});

$("saveButton").addEventListener("click", async () => {
    try {
        const name = await window.compilerAPI.saveFile(
            editor.value
        );

        if (name) {
            $("fileName").textContent = name;
            dirty = false;
            status("Файл сохранён");
        }
    } catch (error) {
        diagnostics(error.message, true);
    }
});

$("exampleSelect").addEventListener("change", event => {
    const name = event.target.value;

    if (examples[name] && canReplace()) {
        const example = examples[name];

        setSource(
            example.source,
            name + ".txt",
            example.input
        );

        status("Пример загружен");
    }

    event.target.value = "";
});

document.addEventListener("keydown", event => {
    if (event.key === "F5") {
        event.preventDefault();
        execute(false);
    }

    if (event.key === "F6") {
        event.preventDefault();
        execute(true);
    }

    if (event.ctrlKey && event.key.toLowerCase() === "s") {
        event.preventDefault();

        if (!running) {
            $("saveButton").click();
        }
    }
});

window.addEventListener("beforeunload", event => {
    if (dirty) {
        event.preventDefault();
        event.returnValue = "";
    }
});

setSource(
    examples.demo.source,
    "demo.txt",
    examples.demo.input
);

/* Editor improvements - v0.8.0 */







editor.addEventListener("keydown", event => {
    if (running) return;

    if (event.key === "Enter") {
        event.preventDefault();

        const position = editor.selectionStart;
        const before = editor.value.slice(0, position);
        const line = before.split("\n").at(-1);

        let indent = line.match(/^[ \t]*/)[0];

        if (/(?:\{|then|else|do)\s*$/.test(line)) {
            indent += "    ";
        }

        editor.setRangeText(
            "\n" + indent,
            editor.selectionStart,
            editor.selectionEnd,
            "end"
        );

        editor.dispatchEvent(new Event("input"));
    }

    

    if (event.ctrlKey && event.key === "]") {
        event.preventDefault();

        const source = editor.value;
        const position = editor.selectionStart;

        const pairs = {
            "(": ")",
            "{": "}",
            ")": "(",
            "}": "{"
        };

        // Ignore comments when matching brackets.
        const clean = source.replace(
            /![^!]*(?:!|$)/g,
            text => " ".repeat(text.length)
        );

        const start = pairs[clean[position]]
            ? position
            : position - 1;

        const bracket = clean[start];
        const target = pairs[bracket];

        if (!target) return;

        const direction =
            bracket === "(" || bracket === "{" ? 1 : -1;

        let depth = 1;

        for (
            let i = start + direction;
            i >= 0 && i < clean.length;
            i += direction
        ) {
            if (clean[i] === bracket) depth++;
            if (clean[i] === target) depth--;

            if (depth === 0) {
                editor.setSelectionRange(i, i + 1);
                updateEditor();
                break;
            }
        }
    }
});

inputEditor.addEventListener("input", () => {
    if (!running) {
        clearResults();
        status("Input data changed");
    }
});


function renderExecutionTrace(container, lines) {
    const rows = lines
        .filter(line => /^\s*\d+\s*\|/.test(line))
        .map(line => line.split("|").map(x => x.trim()));

    const limited = lines.some(
        line => line.includes("TRACE LIMIT REACHED")
    );

    if (!rows.length) {
        container.textContent = "No trace data";
        return;
    }

    let position = 0;

    const controls = document.createElement("div");
    controls.className = "trace-controls";

    const first = document.createElement("button");
    first.textContent = "|<";

    const prev = document.createElement("button");
    prev.textContent = "<";

    const next = document.createElement("button");
    next.textContent = ">";

    const last = document.createElement("button");
    last.textContent = ">|";

    const counter = document.createElement("span");


    controls.append(
        first, prev, counter, next, last
    );

    const details = document.createElement("div");
    details.className = "trace-details";

    const table = createTable(
        ["Step", "Address", "Instruction",
         "Stack", "Memory", "Last output"],
        rows
    );

    function show(index, scroll = true) {
        position = Math.max(
            0, Math.min(index, rows.length - 1)
        );

        const row = rows[position];

        counter.textContent =
            `${position + 1} / ${rows.length}`;


        first.disabled = prev.disabled = position === 0;
        last.disabled = next.disabled =
            position === rows.length - 1;

        details.replaceChildren(createTable(
            ["Property", "Value"],
            [
                ["Instruction address", row[1]],
                ["Executed instruction", row[2]],
                ["Stack (after instruction)", row[3]],
                ["Variable memory", row[4]],
                ["Last output", row[5] || "-"]
            ]
        ));

        const body = table.tBodies[0];

        for (const tr of body.rows)
            tr.classList.remove("trace-active");

        const active = body.rows[position];
        active.classList.add("trace-active");

        if (scroll) {
            active.scrollIntoView({
                block: "nearest"
            });
        }
    }

    first.onclick = () => show(0);
    prev.onclick = () => show(position - 1);
    next.onclick = () => show(position + 1);
    last.onclick = () => show(rows.length - 1);


    Array.from(table.tBodies[0].rows).forEach(
        (row, index) => {
            row.onclick = () => show(index, false);
        }
    );

    container.append(controls, details);

    if (limited) {
        const warning = document.createElement("p");
        warning.className = "trace-warning";
        warning.textContent =
            "Trace recording limit reached.";
        container.append(warning);
    }

    container.append(table);
    show(0, false);
}
