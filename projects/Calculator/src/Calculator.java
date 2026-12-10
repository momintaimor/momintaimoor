import java.awt.*;
import java.awt.event.*;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import javax.swing.*;
import javax.swing.border.EmptyBorder;

/** Java 17 expression workbench, with a lexer, parser, immutable AST and evaluator. */
public final class Calculator {
    enum Kind { NUMBER, PLUS, MINUS, TIMES, DIVIDE, POWER, OPEN, CLOSE, END }
    record Token(Kind kind, String text, int position) {}
    sealed interface Expr permits NumberExpr, Unary, Binary {}
    record NumberExpr(Token token, double value) implements Expr {}
    record Unary(Token operator, Expr operand) implements Expr {}
    record Binary(Expr left, Token operator, Expr right) implements Expr {}
    record Analysis(List<Token> tokens, Expr expression, double result) {}

    static final class ExpressionError extends IllegalArgumentException {
        final int position;
        ExpressionError(String reason, int position) {
            super(reason);
            this.position = position;
        }
    }

    static boolean digit(char ch) { return ch >= '0' && ch <= '9'; }
    static List<Token> lex(String input) {
        if (input.length() > 512) throw new ExpressionError("Expression is too long (512 characters maximum)", 512);
        var tokens = new ArrayList<Token>();
        int i = 0;
        while (i < input.length()) {
            int start = i;
            char ch = input.charAt(i++);
            if (Character.isWhitespace(ch)) continue;
            if (digit(ch) || ch == '.') {
                boolean hasDigit = digit(ch);
                while (i < input.length() && digit(input.charAt(i))) { i++; hasDigit = true; }
                if (ch != '.' && i < input.length() && input.charAt(i) == '.') {
                    i++;
                    while (i < input.length() && digit(input.charAt(i))) { i++; hasDigit = true; }
                }
                if (!hasDigit) throw new ExpressionError("Expected a digit", start);
                if (i < input.length() && (input.charAt(i) == 'e' || input.charAt(i) == 'E')) {
                    int exponent = i++;
                    if (i < input.length() && (input.charAt(i) == '+' || input.charAt(i) == '-')) i++;
                    int firstDigit = i;
                    while (i < input.length() && digit(input.charAt(i))) i++;
                    if (i == firstDigit) throw new ExpressionError("Missing exponent digits", exponent);
                }
                tokens.add(new Token(Kind.NUMBER, input.substring(start, i), start));
            } else {
                Kind kind = switch (ch) {
                    case '+' -> Kind.PLUS;
                    case '-', '−' -> Kind.MINUS;
                    case '*', '×' -> Kind.TIMES;
                    case '/', '÷' -> Kind.DIVIDE;
                    case '^' -> Kind.POWER;
                    case '(' -> Kind.OPEN;
                    case ')' -> Kind.CLOSE;
                    default -> throw new ExpressionError("Unexpected character '" + ch + "'", start);
                };
                tokens.add(new Token(kind, input.substring(start, i), start));
            }
        }
        tokens.add(new Token(Kind.END, "", i));
        return List.copyOf(tokens);
    }

    static final class Parser {
        private final List<Token> tokens;
        private int cursor;
        Parser(List<Token> tokens) { this.tokens = tokens; }
        Token peek() { return tokens.get(cursor); }
        Token take() { return tokens.get(cursor++); }
        boolean at(Kind kind) { return peek().kind() == kind; }

        Expr parse() {
            Expr node = sum();
            if (!at(Kind.END)) throw new ExpressionError("Expected an operator or the end of the expression", peek().position());
            return node;
        }
        private Expr sum() {
            Expr node = product();
            while (at(Kind.PLUS) || at(Kind.MINUS)) {
                Token operator = take();
                node = new Binary(node, operator, product());
            }
            return node;
        }
        private Expr product() {
            Expr node = unary();
            while (at(Kind.TIMES) || at(Kind.DIVIDE)) {
                Token operator = take();
                node = new Binary(node, operator, unary());
            }
            return node;
        }
        private Expr unary() {
            if (at(Kind.PLUS) || at(Kind.MINUS)) return new Unary(take(), unary());
            return power();
        }
        private Expr power() {
            Expr node = primary();
            if (at(Kind.POWER)) return new Binary(node, take(), unary());
            return node;
        }
        private Expr primary() {
            Token token = peek();
            if (at(Kind.NUMBER)) {
                take();
                return new NumberExpr(token, finite(Double.parseDouble(token.text()), token));
            }
            if (at(Kind.OPEN)) {
                take();
                Expr inner = sum();
                if (!at(Kind.CLOSE)) throw new ExpressionError("Expected ')'", peek().position());
                take();
                return inner;
            }
            throw new ExpressionError("Expected a number or '('", token.position());
        }
    }

    static double finite(double value, Token token) {
        if (!Double.isFinite(value)) {
            throw new ExpressionError("Result is outside the finite real-number range", token.position());
        }
        return value;
    }

    static double evaluate(Expr expression) {
        if (expression instanceof NumberExpr n) return n.value();
        if (expression instanceof Unary u) {
            double value = evaluate(u.operand());
            return u.operator().kind() == Kind.MINUS ? -value : value;
        }
        Binary b = (Binary) expression;
        double left = evaluate(b.left()), right = evaluate(b.right());
        double result = switch (b.operator().kind()) {
            case PLUS -> left + right;
            case MINUS -> left - right;
            case TIMES -> left * right;
            case DIVIDE -> {
                if (right == 0.0) throw new ExpressionError("Cannot divide by zero", b.operator().position());
                yield left / right;
            }
            case POWER -> Math.pow(left, right);
            default -> throw new IllegalStateException("Unexpected AST operator");
        };
        return finite(result, b.operator());
    }

    static Analysis analyze(String input) {
        List<Token> tokens = lex(input);
        Expr ast = new Parser(tokens).parse();
        return new Analysis(tokens, ast, evaluate(ast));
    }
    static String number(double value) {
        if (value == 0.0) return "0";
        String result = Double.toString(value);
        return result.endsWith(".0") ? result.substring(0, result.length() - 2) : result;
    }
    static void tree(Expr expr, int depth, StringBuilder out) {
        out.append("  ".repeat(depth));
        if (expr instanceof NumberExpr n) {
            out.append(n.token().text()).append("\n");
        } else if (expr instanceof Unary u) {
            out.append("unary ").append(u.operator().text()).append("\n");
            tree(u.operand(), depth + 1, out);
        } else {
            Binary b = (Binary) expr;
            out.append(b.operator().text()).append("\n");
            tree(b.left(), depth + 1, out);
            tree(b.right(), depth + 1, out);
        }
    }
    static String trace(Analysis analysis) {
        var out = new StringBuilder("TOKENS\n");
        for (Token token : analysis.tokens()) {
            out.append(String.format(Locale.ROOT, "%3d  %-7s %s%n",
                token.position() + 1, token.kind(), token.text()));
        }
        out.append("\nSYNTAX TREE\n");
        tree(analysis.expression(), 0, out);
        out.append("\nRESULT\n").append(number(analysis.result())).append("\n");
        return out.toString();
    }

    static final String[] EXAMPLES = {"2 + 3 * 4", "2^3^2", "-2^2 + (3 + 1)^2", "2^-3 + 7.5e-2", "(3 - 1) / (4 - 4)"};
    private static final Color BG = new Color(14, 23, 41), INK = new Color(231, 243, 252),
        CARD = new Color(23, 36, 58), MUTED = new Color(161, 185, 207),
        MINT = new Color(99, 231, 181), RED = new Color(255, 157, 157);

    private static JLabel label(String value, int size, Color color) {
        var label = new JLabel(value);
        label.setForeground(color);
        label.setFont(new Font(Font.SANS_SERIF, Font.PLAIN, size));
        return label;
    }
    private static void gui(boolean smoke) {
        var frame = new JFrame("Calculator | Expression Workbench");
        frame.setDefaultCloseOperation(WindowConstants.EXIT_ON_CLOSE);
        var canvas = new JPanel(new BorderLayout(16, 16));
        canvas.setBackground(BG);
        canvas.setBorder(new EmptyBorder(20, 22, 20, 22));
        var header = new JPanel(new GridLayout(0, 1, 0, 7));
        header.setOpaque(false);
        header.add(label("JAVA 17  /  EXPRESSION WORKBENCH", 13, MINT));
        var title = label("Calculator", 34, INK);
        title.setFont(title.getFont().deriveFont(Font.BOLD));
        header.add(title);
        header.add(label("See how an expression becomes a syntax tree, then a number.", 15, MUTED));
        var input = new JTextField(EXAMPLES[0], 22);
        input.setFont(new Font(Font.MONOSPACED, Font.PLAIN, 19));
        input.setBackground(CARD);
        input.setForeground(INK);
        input.setCaretColor(MINT);
        input.setBorder(new EmptyBorder(10, 10, 10, 10));
        input.getAccessibleContext().setAccessibleName("Expression");
        var controls = new JPanel(new BorderLayout(8, 0));
        controls.setOpaque(false);
        var go = new JButton("Evaluate");
        controls.add(input, BorderLayout.CENTER);
        controls.add(go, BorderLayout.EAST);
        header.add(controls);
        var result = label(" ", 21, MINT);
        header.add(result);
        var examples = new JComboBox<>(EXAMPLES);
        examples.getAccessibleContext().setAccessibleName("Example expressions");
        header.add(examples);
        canvas.add(header, BorderLayout.NORTH);
        var body = new JTextArea(17, 42);
        body.getAccessibleContext().setAccessibleName("Token and syntax tree trace");
        body.setEditable(false);
        body.setFont(new Font(Font.MONOSPACED, Font.PLAIN, 15));
        body.setBackground(CARD);
        body.setForeground(INK);
        body.setBorder(new EmptyBorder(12, 12, 12, 12));
        var scroll = new JScrollPane(body);
        scroll.setBorder(null);
        canvas.add(scroll, BorderLayout.CENTER);
        canvas.add(label("Operator guide:  +  -  *  /  ^    •    Decimal and scientific notation supported", 13, MUTED), BorderLayout.SOUTH);

        Runnable run = () -> {
            try {
                Analysis analysis = analyze(input.getText());
                body.setText(trace(analysis));
                result.setForeground(MINT);
                result.setText("Result: " + number(analysis.result()));
            } catch (ExpressionError error) {
                result.setForeground(RED);
                result.setText("Error at column " + (error.position + 1));
                body.setText(error.getMessage() + "\n\n" + input.getText() + "\n" + " ".repeat(error.position) + "^");
            }
            body.setCaretPosition(0);
        };
        input.addActionListener(event -> run.run());
        go.addActionListener(event -> run.run());
        examples.addActionListener(event -> {
            input.setText((String) examples.getSelectedItem());
            run.run();
        });
        frame.setContentPane(canvas);
        frame.setMinimumSize(new Dimension(650, 550));
        frame.pack();
        frame.setLocationRelativeTo(null);
        frame.setVisible(true);
        run.run();
        if (smoke) {
            if (!result.getText().equals("Result: 14") || !body.getText().contains("SYNTAX TREE")) {
                throw new AssertionError("Swing view did not render the initial calculation");
            }
            input.setText("1/0");
            go.doClick();
            if (!result.getText().equals("Error at column 2")) throw new AssertionError("Swing error state not rendered");
            frame.dispose();
            System.out.println("Swing smoke test passed.");
        }
    }

    public static void main(String[] args) {
        if (args.length == 0 || args[0].equals("--gui-smoke")) {
            if (GraphicsEnvironment.isHeadless()) {
                System.err.println("A desktop display is needed for Swing. Use --calc or --trace for the terminal.");
                System.exit(2);
            }
            SwingUtilities.invokeLater(() -> {
                try { gui(args.length != 0); }
                catch (Throwable error) { error.printStackTrace(); System.exit(1); }
            });
            return;
        }
        if (args.length == 2 && (args[0].equals("--calc") || args[0].equals("--trace"))) {
            try {
                Analysis analysis = analyze(args[1]);
                System.out.print(args[0].equals("--trace") ? trace(analysis) : number(analysis.result()) + "\n");
            } catch (ExpressionError error) {
                System.err.printf("Column %d: %s%n", error.position + 1, error.getMessage());
                System.exit(1);
            }
        } else {
            System.err.println("Usage: java -jar Calculator.jar [--calc|--trace \"expression\"]");
            System.exit(2);
        }
    }
}
