const {
    app,
    BrowserWindow,
    ipcMain,
    dialog
} = require("electron");

const path = require("node:path");
const fs = require("node:fs/promises");
const os = require("node:os");
const { spawn } = require("node:child_process");

let mainWindow;
let activeProcess = null;
let busy = false;

function createWindow() {
    mainWindow = new BrowserWindow({
        width: 1440,
        height: 900,
        minWidth: 1000,
        minHeight: 650,
        title: "Compiler 321411",
        backgroundColor: "#111827",
        webPreferences: {
            preload: path.join(__dirname, "preload.js"),
            contextIsolation: true,
            nodeIntegration: false,
            sandbox: true
        }
    });

    mainWindow.removeMenu();

    mainWindow.webContents.setWindowOpenHandler(() => ({
        action: "deny"
    }));

    mainWindow.webContents.on("will-navigate", event => {
        event.preventDefault();
    });

    mainWindow.loadFile("index.html");
}

function executablePath() {
    const directory = app.isPackaged
        ? path.join(process.resourcesPath, "bin")
        : path.join(__dirname, "bin");

    return path.join(
        directory,
        process.platform === "win32"
            ? "compiler.exe"
            : "compiler"
    );
}

async function compile(source, input, analyzeOnly) {
    if (busy) {
        throw new Error("Compiler is already running");
    }

    if (typeof source !== "string" ||
        typeof input !== "string") {
        throw new Error("Invalid compiler arguments");
    }

    if (Buffer.byteLength(source, "utf8") > 1000000) {
        throw new Error("Source file is too large");
    }

    if (Buffer.byteLength(input, "utf8") > 1000000) {
        throw new Error("Input is too large");
    }

    busy = true;
    let tempDirectory;

    try {
        const exe = executablePath();

        try {
            await fs.access(exe);
        } catch {
            throw new Error(
                "compiler.exe not found. Build the C++ " +
                "compiler in Visual Studio first."
            );
        }

        tempDirectory = await fs.mkdtemp(
            path.join(os.tmpdir(), "compiler321411-")
        );

        const sourceFile = path.join(
            tempDirectory, "source.txt"
        );

        await fs.writeFile(sourceFile, source, "utf8");

        const args = [sourceFile];

        if (analyzeOnly) {
            args.push("--analyze");
        }

        return await new Promise((resolve, reject) => {
            let stdout = "";
            let stderr = "";
            let bytes = 0;
            let stopped = false;
            let stopReason = "";

            const child = spawn(exe, args, {
                cwd: tempDirectory,
                windowsHide: true,
                shell: false,
                stdio: ["pipe", "pipe", "pipe"]
            });

            activeProcess = child;

            child.stopCompiler = reason => {
                stopped = true;
                stopReason = reason;
                child.kill();
            };

            const timer = setTimeout(() => {
                child.stopCompiler(
                    "Execution time limit exceeded"
                );
            }, 15000);

            function collect(chunk, isError) {
                bytes += Buffer.byteLength(chunk, "utf8");

                if (bytes > 5000000) {
                    child.stopCompiler(
                        "Output size limit exceeded"
                    );
                    return;
                }

                if (isError) {
                    stderr += chunk;
                } else {
                    stdout += chunk;
                }
            }

            child.stdout.setEncoding("utf8");
            child.stderr.setEncoding("utf8");

            child.stdout.on("data", chunk => {
                collect(chunk, false);
            });

            child.stderr.on("data", chunk => {
                collect(chunk, true);
            });

            child.stdin.on("error", () => {});

            child.on("error", error => {
                clearTimeout(timer);
                activeProcess = null;
                reject(error);
            });

            child.on("close", code => {
                clearTimeout(timer);
                activeProcess = null;

                resolve({
                    code,
                    stdout,
                    stderr,
                    stopped,
                    stopReason
                });
            });

            child.stdin.end(input + "\n", "utf8");
        });
    } finally {
        if (tempDirectory) {
            await fs.rm(tempDirectory, {
                recursive: true,
                force: true
            }).catch(() => {});
        }

        busy = false;
    }
}

ipcMain.handle("compiler:run", async (event, data) => {
    return compile(
        data.source,
        data.input,
        data.analyzeOnly === true
    );
});

ipcMain.handle("compiler:stop", () => {
    if (activeProcess) {
        activeProcess.stopCompiler("Stopped by user");
        return true;
    }

    return false;
});

ipcMain.handle("file:open", async () => {
    const result = await dialog.showOpenDialog(
        mainWindow,
        {
            properties: ["openFile"],
            filters: [
                {
                    name: "Source files",
                    extensions: ["txt", "mc"]
                },
                {
                    name: "All files",
                    extensions: ["*"]
                }
            ]
        }
    );

    if (result.canceled) {
        return null;
    }

    const file = result.filePaths[0];
    const stat = await fs.stat(file);

    if (stat.size > 1000000) {
        throw new Error("Source file is too large");
    }

    return {
        name: path.basename(file),
        content: await fs.readFile(file, "utf8")
    };
});

ipcMain.handle("file:save", async (event, content) => {
    if (typeof content !== "string") {
        throw new Error("Invalid file content");
    }

    const result = await dialog.showSaveDialog(
        mainWindow,
        {
            defaultPath: "program.txt",
            filters: [
                {
                    name: "Source files",
                    extensions: ["txt", "mc"]
                }
            ]
        }
    );

    if (result.canceled) {
        return null;
    }

    await fs.writeFile(
        result.filePath,
        content,
        "utf8"
    );

    return path.basename(result.filePath);
});

ipcMain.handle("bytecode:save", async (event, bytes) => {
    if (!Array.isArray(bytes) ||
        bytes.length > 2000000 ||
        !bytes.every(byte => Number.isInteger(byte) &&
            byte >= 0 && byte <= 255)) {
        throw new Error("Invalid bytecode data");
    }

    const result = await dialog.showSaveDialog(mainWindow, {
        defaultPath: "program.bin",
        filters: [
            { name: "Binary bytecode", extensions: ["bin"] }
        ]
    });

    if (result.canceled) return null;

    await fs.writeFile(result.filePath, Buffer.from(bytes));
    return path.basename(result.filePath);
});

app.whenReady().then(createWindow);

app.on("before-quit", () => {
    if (activeProcess) {
        activeProcess.kill();
    }
});

app.on("window-all-closed", () => {
    app.quit();
});