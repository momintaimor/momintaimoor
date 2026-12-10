# Calculator | Java Expression Workbench

A portfolio showcase prepared from scratch: a small arithmetic language with a visual inspector. Instead of only displaying the answer, it reveals what the calculator tokenized and how it grouped the expression. No earlier Calculator source was present in the preparation workspace.

[Try the browser workbench](https://calculator-expression-workbench.mattekiwi5.chatgpt.site/)

## Build and run locally

From this directory, build with a full JDK 17+ using `sh build.sh` on Linux/macOS or `build.cmd` on Windows. This generates `dist/Calculator.jar`; compiled binaries are not checked into this repository. There is also a [ready-to-run Java download](https://calculator-expression-workbench.mattekiwi5.chatgpt.site/Calculator.jar).

- **Windows desktop:** Double-click **Run-Calculator.cmd**.
- **Linux, macOS or Windows terminal:** Run these commands from the Calculator folder.

    java -jar dist/Calculator.jar
    java -jar dist/Calculator.jar --calc "2^3^2"
    java -jar dist/Calculator.jar --trace "-2^2 + (3 + 1)^2"

The first command opens Swing. The others work without a graphical display. Invalid expressions return exit code 1 and a column-specific diagnostic; usage errors return 2. Select an example or type your own in the Swing app and press Enter.

**No install?** Open [Trace Inspector](preview/Trace-Inspector.html) in a browser. It shows five offline, expandable captures from the Java JAR, not a browser-side implementation. To regenerate the captures after a build, run **python preview/generate.py** (Python 3).

## What the examples show

| Expression | Result | Rule |
|---|---:|---|
| 2 + 3 * 4 | 14 | Multiplication binds before addition |
| 2^3^2 | 512 | Powers associate to the right |
| -2^2 + (3 + 1)^2 | 12 | Exponentiation binds before a leading sign |
| 2^-3 + 7.5e-2 | 0.2 | Signed powers and scientific notation |
| (3 - 1) / (4 - 4) | Error | Division by zero is reported at the operator |

## Architecture

1. The **lexer** scans expression text into immutable, position-aware tokens.
2. The **recursive-descent parser** uses precedence levels to construct an immutable AST: number, unary and binary nodes.
3. The **evaluator** walks the AST, enforcing finite real results and detecting divide-by-zero.
4. The **Swing view and CLI** share the same implementation and trace formatter. Neither uses a scripting engine or external dependencies.

Grammar (each starred group repeats zero or more times):

    sum     = product (('+' | '-') product)*
    product = unary (('*' | '/') unary)*
    unary   = ('+' | '-') unary | power
    power   = primary ('^' unary)?
    primary = NUMBER | '(' sum ')'

## Build and test

Use a **full JDK 17+** (including javac and jar), then run **sh build.sh** on macOS/Linux or **build.cmd** on Windows. Both scripts run 38 checks before packaging the JAR. The checks cover precedence, associativity, signs, nesting, AST shape, malformed inputs, diagnostics and floating-point boundaries.

## Limits

Uses Java doubles, not exact decimal arithmetic: ordinary rounding and underflow apply. Non-real or infinite results are rejected. Input length is capped at 512 characters. The grammar intentionally omits functions, variables and implicit multiplication, so enter 2*(3+4), not 2(3+4).
