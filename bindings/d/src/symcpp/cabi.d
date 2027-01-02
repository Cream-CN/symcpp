// Low-level extern(C) declarations for the SymC++ C ABI.
// Mirrors include/symcpp/symcpp.h; prefer the safe API in package.d.
module symcpp.cabi;

enum uint SYM_PARSE_IMPLICIT = 1u;
enum uint SYM_PARSE_CONVERT_XOR = 2u;
enum uint SYM_PARSE_RATIONAL = 4u;

struct SymExpandOptionsRaw {
    int deep;
    int power_base;
    int power_exp;
    int mul;
    int log;
    int multinomial;
    int basic;
    int func;
    int force;
    int factor;
    int exact;
    int frac;
    int numer;
    int denom;
    int has_modulus;
    long modulus;
}

extern(C) nothrow @nogc:

int sym_last_status();
const(char)* sym_status_message(int status);

void sym_expr_free(void* expr);
void sym_string_free(char* s);

void* sym_symbol(const(char)* name);
void* sym_integer(long value);
void* sym_rational(long p, long q);
void* sym_imaginary_unit();
void* sym_exp1();
void* sym_pi();
void* sym_zoo();
void* sym_exp(const(void)* arg);
void* sym_log(const(void)* arg);
void* sym_factorial(const(void)* n);
void* sym_subfactorial(const(void)* arg);
void* sym_factorial2(const(void)* arg);
void* sym_rising_factorial(const(void)* x, const(void)* k);
void* sym_falling_factorial(const(void)* x, const(void)* k);
void* sym_binomial(const(void)* n, const(void)* k);
void* sym_add(void** args, size_t nargs);
void* sym_mul(void** args, size_t nargs);
void* sym_pow(const(void)* base, const(void)* exp);

void* sym_evalf(const(void)* expr, int n);

void* sym_expand(const(void)* expr);
void* sym_expand_with_options(const(void)* expr,
                              const(SymExpandOptionsRaw)* options);
void* sym_expand_mul(const(void)* expr, int deep);
void* sym_expand_multinomial(const(void)* expr, int deep);
void* sym_expand_log(const(void)* expr, int deep, int force, int factor);
void* sym_expand_power_base(const(void)* expr, int deep, int force);
void* sym_expand_power_exp(const(void)* expr, int deep);
void* sym_expand_func(const(void)* expr, int deep);

void* sym_sympify(const(char)* text);
void* sym_parse_expr(const(char)* text);
void* sym_parse_expr_ex(const(char)* text, uint flags);

int sym_assumption(const(void)* expr, const(char)* fact);

char* sym_str(const(void)* expr);
char* sym_srepr(const(void)* expr);
char* sym_latex(const(void)* expr);

void* sym_boolean_true();
void* sym_boolean_false();
void* sym_as_boolean(const(void)* expr);
void* sym_not(const(void)* expr);
void* sym_and(void** args, size_t nargs);
void* sym_or(void** args, size_t nargs);
void* sym_xor(void** args, size_t nargs);
void* sym_nand(void** args, size_t nargs);
void* sym_nor(void** args, size_t nargs);
void* sym_xnor(void** args, size_t nargs);
void* sym_exclusive(void** args, size_t nargs);
void* sym_implies(const(void)* a, const(void)* b);
void* sym_equivalent(void** args, size_t nargs);
void* sym_ite(const(void)* condition, const(void)* true_branch,
              const(void)* false_branch);

int sym_is_literal(const(void)* expr);
int sym_is_nnf(const(void)* expr, int simplify);
int sym_is_cnf(const(void)* expr);
int sym_is_dnf(const(void)* expr);
int sym_is_anf(const(void)* expr);

void* sym_to_nnf(const(void)* expr, int simplify, const(char)* form);
void* sym_to_cnf(const(void)* expr, int simplify, int force);
void* sym_to_dnf(const(void)* expr, int simplify, int force);
void* sym_to_anf(const(void)* expr, int deep);
void* sym_eliminate_implications(const(void)* expr, const(char)* form);
void* sym_simplify_logic(const(void)* expr, const(char)* form, int deep,
                         int force, const(void)* dontcare_or_null);

long sym_gateinputcount(const(void)* expr);

long sym_ntheory_prime(long n);
long sym_ntheory_primepi(long n);
long sym_ntheory_nextprime(long n, long ith);
long sym_ntheory_prevprime(long n);
long sym_ntheory_primorial(long n, int nth);
int sym_ntheory_isprime(long n);
long sym_ntheory_factorint(long n, long* out_primes, long* out_exponents,
                           size_t capacity);
long sym_ntheory_divisors(long n, long* out_values, size_t capacity);
long sym_ntheory_totient(long n);
long sym_ntheory_mobius(long n);
long sym_ntheory_symmetric_residue(long a, long m);
int sym_ntheory_crt(const(long)* moduli, const(long)* residues, size_t n,
                    int symmetric, int check, long* out_residue,
                    long* out_modulus);
long sym_ntheory_legendre_symbol(long a, long p);
long sym_ntheory_jacobi_symbol(long m, long n);
