use symcpp::{ntheory, Expr};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let x = Expr::symbol("x")?;
    let expr = x.add(&Expr::integer(1)?)?.pow(&Expr::integer(2)?)?;
    println!("expr = {expr}");
    println!("expanded = {}", expr.expand()?);
    println!("latex = {}", expr.expand()?.latex()?);
    println!("pi(20) = {}", Expr::pi()?.evalf(20)?);
    println!("x positive? {:?}", x.assumption("positive")?);
    println!("factorint(360) = {:?}", ntheory::factorint(360)?);
    Ok(())
}
