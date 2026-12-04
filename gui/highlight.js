"use strict";

(() => {
    const editor = document.getElementById("sourceEditor");

    const wrapper = document.createElement("div");
    wrapper.className = "highlight-editor";

    const layer = document.createElement("pre");
    layer.id = "syntaxLayer";
    layer.setAttribute("aria-hidden", "true");

    editor.parentNode.insertBefore(wrapper, editor);
    wrapper.append(layer, editor);

    const keywords = new Set([
        "if", "then", "else", "for", "to",
        "do", "while", "read", "write"
    ]);

    const operators = new Set([
        "NE", "EQ", "LT", "LE", "GT", "GE",
        "plus", "min", "or", "mult",
        "div", "and", "as", "~"
    ]);

    const types = new Set(["#", "@", "&"]);
    const booleans = new Set(["true", "false"]);

    const numberPattern =
        /^(?:[01]+[Bb]|[0-7]+[Oo]|[0-9][0-9A-Fa-f]*[Hh]|[0-9]+[Dd]?|(?:[0-9]*\.[0-9]+)(?:[Ee][+-]?[0-9]+)?|[0-9]+[Ee][+-]?[0-9]+)$/;

    function classify(token) {
        if (token.startsWith("!")) {
            return token.length > 1 && token.endsWith("!")
                ? "syntax-comment"
                : "syntax-invalid";
        }

        if (keywords.has(token))
            return "syntax-keyword";

        if (operators.has(token))
            return "syntax-operator";

        if (types.has(token))
            return "syntax-type";

        if (booleans.has(token))
            return "syntax-boolean";

        if (/^[0-9.]/.test(token)) {
            return numberPattern.test(token)
                ? "syntax-number"
                : "syntax-invalid";
        }

        if (/^[{}();,:]$/.test(token))
            return "syntax-separator";

        if (/^[A-Za-z][A-Za-z0-9]*$/.test(token))
            return "syntax-identifier";

        if (/^\s+$/.test(token))
            return "";

        return "syntax-invalid";
    }

    function syncScroll() {
        layer.scrollTop = editor.scrollTop;
        layer.scrollLeft = editor.scrollLeft;
    }

    let previousSource = null;

    function render() {
        const source = editor.value;

        if (source === previousSource) {
            syncScroll();
            return;
        }

        previousSource = source;

        const pattern =
            /![^!]*(?:!|$)|[A-Za-z][A-Za-z0-9]*|[0-9.](?:[Ee][+-]|[A-Za-z0-9.])*|[{}();,:#@&~]|\s+|[\s\S]/g;

        const fragment = document.createDocumentFragment();

        for (const match of source.matchAll(pattern)) {
            const token = match[0];
            const className = classify(token);

            if (!className) {
                fragment.append(
                    document.createTextNode(token)
                );
                continue;
            }

            const span = document.createElement("span");
            span.className = className;
            span.textContent = token;
            fragment.append(span);
        }

        // Preserve the last empty line.
        fragment.append(document.createTextNode("\n"));

        layer.replaceChildren(fragment);
        syncScroll();
    }

    editor.addEventListener("input", render);
    editor.addEventListener("scroll", syncScroll);

    window.addEventListener("resize", syncScroll);

    // Also refresh after opening files and loading examples.
    const originalUpdateEditor = window.updateEditor;

    if (typeof originalUpdateEditor === "function") {
        window.updateEditor = function (...args) {
            originalUpdateEditor.apply(this, args);
            render();
        };
    }

    render();
})();