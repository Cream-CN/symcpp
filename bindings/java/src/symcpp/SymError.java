package symcpp;

/** Exception thrown when a C ABI call reports a non-OK status. */
public class SymError extends RuntimeException {
    private static final long serialVersionUID = 1L;

    private final SymStatus status;

    public SymError(SymStatus status, String message) {
        super(message);
        this.status = status;
    }

    public SymStatus getStatus() {
        return status;
    }
}
