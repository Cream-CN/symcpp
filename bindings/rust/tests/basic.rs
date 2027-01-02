use symcpp::{logic, ntheory, ExpandOptions, Expr, PARSE_CONVERT_XOR, PARSE_IMPLICIT};

#[test]
fn construction_printing_and_arithmetic() {
    let x = Expr::symbol("x").unwrap();
    let one = Expr::integer(1).unwrap();
    let expr = x.add(&one).unwrap().pow(&Expr::integer(2).unwrap()).unwrap();
    assert_eq!(expr.to_str().unwrap(), "(x + 1)**2");
    assert_eq!(expr.srepr().unwrap(), "Pow(Add(Integer(1), Symbol('x')), Integer(2))");
    assert_eq!(expr.latex().unwrap(), r"\left(x + 1\right)^{2}");
    let expanded = expr.expand().unwrap();
    assert_eq!(expanded.to_str().unwrap(), "x**2 + 2*x + 1");
    let half = Expr::rational(1, 2).unwrap();
    assert_eq!(half.add(&Expr::rational(1, 3).unwrap()).unwrap().to_str().unwrap(), "5/6");
    assert_eq!(Expr::rational(1, 0).unwrap_err().status, 2);
}

#[test]
fn parsing_and_expand_options() {
    let x = Expr::parse_expr("(x + 1)**2").unwrap();
    assert_eq!(x.expand().unwrap().to_str().unwrap(), "x**2 + 2*x + 1");
    assert_eq!(
        Expr::parse_expr_ex("2x^2", PARSE_IMPLICIT | PARSE_CONVERT_XOR)
            .unwrap()
            .to_str()
            .unwrap(),
        "2*x**2"
    );
    assert_eq!(
        Expr::parse_expr("(3*x + 1)**2")
            .unwrap()
            .expand_with(&ExpandOptions { modulus: Some(5), ..Default::default() })
            .unwrap()
            .to_str()
            .unwrap(),
        "4*x**2 + x + 1"
    );
    assert!(Expr::parse_expr("1 +").is_err());
}

#[test]
fn evalf_constants_and_assumptions() {
    assert_eq!(Expr::pi().unwrap().evalf(15).unwrap().to_str().unwrap(), "3.14159265358979");
    assert_eq!(
        Expr::exp1().unwrap().evalf(15).unwrap().to_str().unwrap(),
        "2.71828182845905"
    );
    let two = Expr::integer(2).unwrap();
    assert_eq!(two.assumption("positive").unwrap(), Some(true));
    assert_eq!(two.assumption("zero").unwrap(), Some(false));
    assert_eq!(Expr::symbol("x").unwrap().assumption("positive").unwrap(), None);
    assert!(two.assumption("no_such_fact").is_err());
    let i = Expr::imaginary_unit().unwrap();
    let e = Expr::pi().unwrap().mul(&i).unwrap().exp().unwrap();
    assert_eq!(e.to_str().unwrap(), "-1");
}

#[test]
fn logic_wrappers() {
    let x = Expr::symbol("x").unwrap();
    let y = Expr::symbol("y").unwrap();
    let not_x = logic::not(&x).unwrap();
    let not_y = logic::not(&y).unwrap();
    assert_eq!(not_x.to_str().unwrap(), "~x");
    let imp = logic::implies(&x, &y).unwrap();
    assert_eq!(logic::to_cnf(&imp, false, false).unwrap().to_str().unwrap(), "y | ~x");
    assert_eq!(logic::gateinputcount(&logic::xor(&[&x, &y]).unwrap()).unwrap(), 2);
    let conjunction = logic::and(&[&x, &y]).unwrap();
    assert!(logic::is_cnf(&conjunction).unwrap());
    assert_eq!(
        logic::simplify_logic(
            &logic::and(&[
                &logic::or(&[&x, &y]).unwrap(),
                &logic::or(&[&x, &not_y]).unwrap()
            ])
            .unwrap(),
            None,
            true,
            false
        )
        .unwrap()
        .to_str()
        .unwrap(),
        "x"
    );
}

#[test]
fn ntheory_wrappers() {
    assert_eq!(ntheory::prime(10).unwrap(), 29);
    assert!(ntheory::isprime(97).unwrap());
    assert_eq!(ntheory::factorint(360).unwrap(), vec![(2, 3), (3, 2), (5, 1)]);
    assert_eq!(ntheory::divisors(12).unwrap(), vec![1, 2, 3, 4, 6, 12]);
    assert_eq!(ntheory::totient(12).unwrap(), 4);
    assert_eq!(ntheory::mobius(30).unwrap(), -1);
    assert_eq!(ntheory::crt(&[6, 10], &[4, 6], false, true).unwrap(), Some((16, 30)));
    assert_eq!(ntheory::crt(&[12, 6], &[3, 4], false, true).unwrap(), None);
    assert_eq!(ntheory::crt(&[], &[], false, true).unwrap(), Some((0, 1)));
    assert!(ntheory::crt(&[6], &[1, 2], false, true).is_err());
    assert_eq!(ntheory::legendre_symbol(3, 7).unwrap(), -1);
    assert_eq!(ntheory::jacobi_symbol(2, 15).unwrap(), 1);
    assert!(ntheory::prime(0).is_err());
}

#[test]
fn edge_semantics_and_error_status() {
    let x = Expr::symbol("x").unwrap();
    let y = Expr::symbol("y").unwrap();

    // Empty variadic n-ary calls match the C++ identities.
    assert_eq!(logic::and(&[]).unwrap().to_str().unwrap(), "True");
    assert_eq!(logic::or(&[]).unwrap().to_str().unwrap(), "False");
    assert_eq!(Expr::add_all(&[]).unwrap().to_str().unwrap(), "0");
    assert_eq!(Expr::mul_all(&[]).unwrap().to_str().unwrap(), "1");

    // Invalid evalf digits are rejected with invalid-argument status.
    assert_eq!(x.evalf(0).unwrap_err().status, 1);
    assert_eq!(x.evalf(-1).unwrap_err().status, 1);

    // Array queries for trivial inputs.
    assert!(ntheory::factorint(1).unwrap().is_empty());
    assert_eq!(ntheory::divisors(1).unwrap(), vec![1]);

    // Contradictory congruence returns None (status 0, OK), while the empty
    // CRT stays a successful identity and length mismatch is an error.
    assert_eq!(
        ntheory::crt(&[2, 4], &[1, 2], false, true).unwrap(),
        None
    );
    assert_eq!(ntheory::crt(&[], &[], false, true).unwrap(), Some((0, 1)));
    assert!(ntheory::crt(&[6], &[1, 2], false, true).is_err());

    // Unknown assumption name is an error, not a silent Unknown.
    assert!(x.assumption("not_a_fact").is_err());

    // Explicit default-equivalent boolean conversions.
    assert!(logic::is_nnf(&x, true).unwrap());
    assert!(logic::to_anf(&x, true).is_ok());
    assert!(logic::to_nnf(&x, true, None).is_ok());

    // A successful call after an error on the same thread must not observe
    // a stale thread-local status.
    assert!(ntheory::prime(0).is_err());
    assert_eq!(ntheory::prime(10).unwrap(), 29);

    // ExpandOptions default keeps the standard hints enabled.
    let opts = ExpandOptions::default();
    assert!(opts.deep && opts.mul && opts.log && opts.basic);
    assert!(!opts.func && !opts.force && opts.modulus.is_none());
    let expanded = x
        .mul(&y)
        .unwrap()
        .expand_with(&opts)
        .unwrap()
        .to_str()
        .unwrap();
    assert!(expanded.contains("x") && expanded.contains("y"));
}
