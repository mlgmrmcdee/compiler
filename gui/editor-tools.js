"use strict";

(() => {
    const editor = document.getElementById("sourceEditor");
    const diagnostics =
        document.getElementById("diagnostics");

    // Install highlighting only if the previous
    // highlighting module is not present.

    if (!document.getElementById("syntaxLayer")) {
        const wrapper = document.createElement("div");
        wrapper.className = "highlight-editor";

        const layer = document.createElement("pre");
        layer.id = "syntaxLayer";
        layer.setAttribute("aria-hidden", "true");

        editor.parentNode.insertBefore(wrapper, editor);
        wrapper.append(layer, editor);

        const keywords = new Set(
            "if then else for to do while read write"
                .split(" ")
        );

        const operators = new Set(
            "NE EQ LT LE GT GE plus min or mult div and as ~"
                .split(" ")
        );

        function classify(token) {
            if (token.startsWith("!"))
                return token.length > 1 &&
                    token.endsWith("!")
                    ? "syntax-comment"
                    : "syntax-invalid";

            if (keywords.has(token))
                return "syntax-keyword";

            if (operators.has(token))
                return "syntax-operator";

            if (["#", "@", "&"].includes(token))
                return "syntax-type";

            if (["true", "false"].includes(token))
                return "syntax-boolean";

            if (/^[0-9.]/.test(token)) {
                const valid =
                    /^(?:[01]+[Bb]|[0-7]+[Oo]|[0-9][0-9A-Fa-f]*[Hh]|[0-9]+[Dd]?|[0-9]*\.[0-9]+(?:[Ee][+-]?[0-9]+)?|[0-9]+[Ee][+-]?[0-9]+)$/;

                return valid.test(token)
                    ? "syntax-number"
                    : "syntax-invalid";
            }

            return "";
        }

        let previous = null;

        function sync() {
            layer.scrollTop = editor.scrollTop;
            layer.scrollLeft = editor.scrollLeft;
        }

        function render() {
            if (editor.value === previous) {
                sync();
                return;
            }

            previous = editor.value;

            const fragment =
                document.createDocumentFragment();

            const pattern =
                /![^!]*(?:!|$)|[A-Za-z][A-Za-z0-9]*|[0-9.](?:[Ee][+-]|[A-Za-z0-9.])*|[\s\S]/g;

            for (const match of previous.matchAll(pattern)) {
                const span = document.createElement("span");
                span.className = classify(match[0]);
                span.textContent = match[0];
                fragment.append(span);
            }

            fragment.append(
                document.createTextNode("\n")
            );

            layer.replaceChildren(fragment);
            sync();
        }

        editor.addEventListener("input", render);
        editor.addEventListener("scroll", sync);

        const original = window.updateEditor;

        window.updateEditor = function (...args) {
            original.apply(this, args);
            render();
        };

        render();
    }

    // Avoid installing the previous editor update twice.

    if (typeof window.goToDiagnostic !== "function") {
        



        editor.addEventListener("keydown", event => {
            if (editor.readOnly) return;

            

            if (event.key === "Enter") {
                event.preventDefault();

                const before = editor.value.slice(
                    0, editor.selectionStart
                );

                const line = before.split("\n").at(-1);
                let indent = line.match(/^[ \t]*/)[0];

                if (/(?:\{|then|else|do)\s*$/.test(line))
                    indent += "    ";

                editor.setRangeText(
                    "\n" + indent,
                    editor.selectionStart,
                    editor.selectionEnd,
                    "end"
                );

                editor.dispatchEvent(new Event("input"));
            }
        });

        document.getElementById("inputEditor")
            .addEventListener("input", () => {
                if (!editor.readOnly) {
                    clearResults();
                    status("Input data changed");
                }
            });
    }
})();