package symcpp;

/** Bit flags accepted by {@link Sym#parseExprEx(String, int)}. */
public final class ParseFlags {
    public static final int NONE = 0;
    public static final int IMPLICIT = 1;
    public static final int CONVERT_XOR = 2;
    public static final int RATIONAL = 4;

    private ParseFlags() {
    }
}
