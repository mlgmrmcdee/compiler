const {
    contextBridge,
    ipcRenderer
} = require("electron");

contextBridge.exposeInMainWorld("compilerAPI", {
    run: (source, input, analyzeOnly) =>
        ipcRenderer.invoke("compiler:run", {
            source,
            input,
            analyzeOnly
        }),

    stop: () =>
        ipcRenderer.invoke("compiler:stop"),

    openFile: () =>
        ipcRenderer.invoke("file:open"),

    saveFile: content =>
        ipcRenderer.invoke("file:save", content),

    saveBytecode: bytes =>
        ipcRenderer.invoke("bytecode:save", bytes)
});