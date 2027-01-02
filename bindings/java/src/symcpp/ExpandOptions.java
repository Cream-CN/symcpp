package symcpp;

/**
 * Java counterpart of {@code sym_expand_options_t}.  Defaults mirror SymPy's
 * default {@code expand()} hints: {@code deep}, {@code power_base},
 * {@code power_exp}, {@code mul}, {@code log}, {@code multinomial} and
 * {@code basic} are enabled; the remaining hints and modulus are disabled.
 */
public final class ExpandOptions implements Cloneable {
    private boolean deep = true;
    private boolean powerBase = true;
    private boolean powerExp = true;
    private boolean mul = true;
    private boolean log = true;
    private boolean multinomial = true;
    private boolean basic = true;
    private boolean func = false;
    private boolean force = false;
    private boolean factor = false;
    private boolean exact = false;
    private boolean frac = false;
    private boolean numer = false;
    private boolean denom = false;
    private boolean hasModulus = false;
    private long modulus = 0;

    public ExpandOptions() {
    }

    private ExpandOptions(ExpandOptions other) {
        deep = other.deep;
        powerBase = other.powerBase;
        powerExp = other.powerExp;
        mul = other.mul;
        log = other.log;
        multinomial = other.multinomial;
        basic = other.basic;
        func = other.func;
        force = other.force;
        factor = other.factor;
        exact = other.exact;
        frac = other.frac;
        numer = other.numer;
        denom = other.denom;
        hasModulus = other.hasModulus;
        modulus = other.modulus;
    }

    public boolean isDeep() { return deep; }
    public ExpandOptions setDeep(boolean value) { deep = value; return this; }

    public boolean isPowerBase() { return powerBase; }
    public ExpandOptions setPowerBase(boolean value) { powerBase = value; return this; }

    public boolean isPowerExp() { return powerExp; }
    public ExpandOptions setPowerExp(boolean value) { powerExp = value; return this; }

    public boolean isMul() { return mul; }
    public ExpandOptions setMul(boolean value) { mul = value; return this; }

    public boolean isLog() { return log; }
    public ExpandOptions setLog(boolean value) { log = value; return this; }

    public boolean isMultinomial() { return multinomial; }
    public ExpandOptions setMultinomial(boolean value) { multinomial = value; return this; }

    public boolean isBasic() { return basic; }
    public ExpandOptions setBasic(boolean value) { basic = value; return this; }

    public boolean isFunc() { return func; }
    public ExpandOptions setFunc(boolean value) { func = value; return this; }

    public boolean isForce() { return force; }
    public ExpandOptions setForce(boolean value) { force = value; return this; }

    public boolean isFactor() { return factor; }
    public ExpandOptions setFactor(boolean value) { factor = value; return this; }

    public boolean isExact() { return exact; }
    public ExpandOptions setExact(boolean value) { exact = value; return this; }

    public boolean isFrac() { return frac; }
    public ExpandOptions setFrac(boolean value) { frac = value; return this; }

    public boolean isNumer() { return numer; }
    public ExpandOptions setNumer(boolean value) { numer = value; return this; }

    public boolean isDenom() { return denom; }
    public ExpandOptions setDenom(boolean value) { denom = value; return this; }

    public boolean hasModulus() { return hasModulus; }
    public ExpandOptions setHasModulus(boolean value) { hasModulus = value; return this; }

    public long getModulus() { return modulus; }
    public ExpandOptions setModulus(long value) { modulus = value; return this; }

    public ExpandOptions copy() {
        return new ExpandOptions(this);
    }

    @Override
    public ExpandOptions clone() {
        return new ExpandOptions(this);
    }

    int[] toFlags() {
        return new int[] {
            deep ? 1 : 0,
            powerBase ? 1 : 0,
            powerExp ? 1 : 0,
            mul ? 1 : 0,
            log ? 1 : 0,
            multinomial ? 1 : 0,
            basic ? 1 : 0,
            func ? 1 : 0,
            force ? 1 : 0,
            factor ? 1 : 0,
            exact ? 1 : 0,
            frac ? 1 : 0,
            numer ? 1 : 0,
            denom ? 1 : 0,
            hasModulus ? 1 : 0
        };
    }
}
