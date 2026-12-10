public final class CalculatorTest {
    private static int passed;
    private static void equal(String input, double expected) {
        double actual = Calculator.analyze(input).result();
        double tolerance = 1.e-12 * Math.max(Math.abs(expected), 1.e-300);
        if (expected == 0 ? actual != 0 : Math.abs(actual - expected) > tolerance)
            throw new AssertionError(input + ": expected " + expected + ", got " + actual);
        passed++;
    }
    private static void invalid(String input, String reason, int position) {
        try {
            Calculator.analyze(input);
            throw new AssertionError("Accepted invalid input: " + input);
        } catch (Calculator.ExpressionError e) {
            if (!e.getMessage().contains(reason) || e.position != position)
                throw new AssertionError("Unexpected diagnostic: " + e.getMessage() + " at " + e.position);
        }
        passed++;
    }
    public static void main(String[] args) {
        equal("2 + 3 * 4", 14); equal("(2 + 3) * 4", 20); equal("2*(3+(4-1))", 12);
        equal("20 / 5 / 2", 2); equal("9-3-2", 4); equal("2^3^2", 512); equal("(2^3)^2", 64);
        equal("-2^2", -4); equal("(-2)^2", 4); equal("2^-3", .125); equal("--+2", 2);
        equal("2 × (5 − 1) ÷ 4", 2); equal(".25 + 2.", 2.25); equal("3E-2 + .2", .23);
        equal("0.1+0.2", .3); equal("(-0.0)", 0); equal("2^0", 1); equal("1e-400", 0);
        invalid("", "Expected a number", 0); invalid("  ", "Expected a number", 2);
        invalid("2(3)", "Expected an operator", 1); invalid("2 3", "Expected an operator", 2);
        invalid("2+", "Expected a number", 2); invalid("(2+3", "Expected ')'", 4);
        invalid("2)", "Expected an operator", 1); invalid("2&3", "Unexpected character", 1);
        invalid(".", "Expected a digit", 0); invalid("3e+", "Missing exponent digits", 1);
        invalid("2.3.4", "Expected an operator", 3); invalid("1/0", "Cannot divide by zero", 1);
        invalid("1/(-0)", "Cannot divide by zero", 1); invalid("(-1)^0.5", "finite real-number", 4);
        invalid("1e309", "finite real-number", 0); invalid("1e308*10", "finite real-number", 5);
        invalid("1+".repeat(256) + "1", "too long", 512);
        var a = Calculator.analyze("1 + 2 * 3");
        if (!(a.expression() instanceof Calculator.Binary b) || b.operator().kind() != Calculator.Kind.PLUS ||
                !(b.right() instanceof Calculator.Binary child) || child.operator().kind() != Calculator.Kind.TIMES)
            throw new AssertionError("Incorrect tree structure");
        passed++;
        if (!Calculator.trace(a).contains("SYNTAX TREE\n+\n  1\n  *\n    2\n    3\n"))
            throw new AssertionError("Trace does not show tree structure");
        passed++;
        equal("(".repeat(255) + "1" + ")".repeat(255), 1);
        System.out.println(passed + " Calculator checks passed.");
    }
}
