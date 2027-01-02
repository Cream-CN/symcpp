package symcpp;

/** Status codes returned by the SymC++ C ABI. */
public enum SymStatus {
    OK(0),
    INVALID_ARGUMENT(1),
    DOMAIN(2),
    OUT_OF_MEMORY(3),
    NOT_IMPLEMENTED(4),
    INTERNAL(5);

    private final int code;

    SymStatus(int code) {
        this.code = code;
    }

    public int code() {
        return code;
    }

    public static SymStatus fromCode(int code) {
        for (SymStatus status : values()) {
            if (status.code == code) {
                return status;
            }
        }
        return INTERNAL;
    }
}
