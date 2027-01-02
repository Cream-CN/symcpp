package symcpp;

/** Result of {@link Sym#crt(long[], long[], boolean, boolean)}. */
public final class CrtResult {
    public final boolean found;
    public final long residue;
    public final long modulus;

    public CrtResult(boolean found, long residue, long modulus) {
        this.found = found;
        this.residue = residue;
        this.modulus = modulus;
    }

    public boolean found() {
        return found;
    }

    public long residue() {
        return residue;
    }

    public long modulus() {
        return modulus;
    }

    @Override
    public String toString() {
        if (!found) {
            return "CrtResult[none]";
        }
        return "CrtResult[" + residue + " mod " + modulus + "]";
    }
}
