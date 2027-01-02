package symcpp;

/** One prime factor and its exponent, as returned by {@link Sym#factorInt(long)}. */
public final class Factor {
    public final long prime;
    public final long exponent;

    public Factor(long prime, long exponent) {
        this.prime = prime;
        this.exponent = exponent;
    }

    public long prime() {
        return prime;
    }

    public long exponent() {
        return exponent;
    }

    @Override
    public String toString() {
        return prime + "^" + exponent;
    }
}
