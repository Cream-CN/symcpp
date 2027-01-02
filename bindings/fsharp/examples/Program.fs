module Program

open System
open SymCpp

[<EntryPoint>]
let main _ =
    try
        use x = symbol "x"
        use one = integer 1L
        use two = integer 2L
        use sum = add [ x; one ]
        use expr = pow sum two
        use expanded = expand expr
        printfn "expr: %s" (expr.Str())
        printfn "expanded: %s" (expanded.Str())
        printfn "latex: %s" (expanded.LaTeX())
        use piExpr = pi ()
        use value = evalf 20 piExpr
        printfn "pi: %s" (value.Str())
        0
    with ex ->
        eprintfn "symcpp F# example failed: %s" ex.Message
        1
