package symcpp;

/** Three-valued result of an assumption query. */
public enum TriState {
    UNKNOWN(-1),
    NO(0),
    YES(1);

    private final int code;

    TriState(int code) {
        this.code = code;
    }

    public int code() {
        return code;
    }

    public static TriState fromCode(int code) {
        if (code == 1) {
            return YES;
        }
        if (code == 0) {
            return NO;
        }
        if (code == -1) {
            return UNKNOWN;
        }
        throw new IllegalArgumentException("unexpected assumption result: " + code);
    }
}
