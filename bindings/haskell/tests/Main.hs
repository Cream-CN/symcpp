module Main (main) where

import qualified SymCpp as S

right :: Show e => Either e a -> IO a
right (Right x) = pure x
right (Left e) = error ("unexpected failure: " ++ show e)

expectLeft :: Either e a -> IO ()
expectLeft (Left _) = pure ()
expectLeft (Right _) = error "expected failure, got a Right value"

assertEq :: (Eq a, Show a) => String -> a -> a -> IO ()
assertEq label actual expected
  | actual == expected = pure ()
  | otherwise =
      error
        ( label
            ++ " mismatch:\n  actual:   "
            ++ show actual
            ++ "\n  expected: "
            ++ show expected
        )

strOf :: S.Expr -> IO String
strOf e = S.toString e >>= right

main :: IO ()
main = do
  x <- right =<< S.symbol "x"
  y <- right =<< S.symbol "y"
  one <- right =<< S.integer 1
  two <- right =<< S.integer 2
  sumE <- right =<< S.add [x, one]
  expr <- right =<< S.pow sumE two
  exprText <- strOf expr
  assertEq "expr" exprText "(x + 1)**2"
  sreprText <- right =<< S.toSRepr expr
  assertEq "srepr" sreprText "Pow(Add(Integer(1), Symbol('x')), Integer(2))"
  latexText <- right =<< S.toLaTeX expr
  assertEq "latex" latexText "\\left(x + 1\\right)^{2}"

  expanded <- right =<< S.expand expr
  expandedText <- strOf expanded
  assertEq "expand" expandedText "x**2 + 2*x + 1"
  expandedLatex <- right =<< S.toLaTeX expanded
  assertEq "expand latex" expandedLatex "x^{2} + 2 x + 1"

  half <- right =<< S.rational 1 2
  third <- right =<< S.rational 1 3
  sumRat <- right =<< S.add [half, third]
  sumRatText <- strOf sumRat
  assertEq "rational add" sumRatText "5/6"
  expectLeft =<< S.rational 1 0

  piE <- right =<< S.pi
  pi15 <- right =<< S.evalf piE 15
  pi15Text <- strOf pi15
  assertEq "evalf pi" pi15Text "3.14159265358979"

  parsed <- right =<< S.parseExprEx "2x^2" [S.ParseImplicit, S.ParseConvertXor]
  parsedText <- strOf parsed
  assertEq "parse flags" parsedText "2*x**2"

  input <- right =<< S.parseExpr "(3*x + 1)**2"
  modded <-
    right
      =<< S.expandWithOptions
        input
        S.defaultExpandOptions {S.optModulus = Just 5}
  moddedText <- strOf modded
  assertEq "mod expand" moddedText "4*x**2 + x + 1"

  posTwo <- right =<< S.assumption two "positive"
  assertEq "assumption positive" posTwo (Just True)
  zeroTwo <- right =<< S.assumption two "zero"
  assertEq "assumption zero" zeroTwo (Just False)
  posX <- right =<< S.assumption x "positive"
  assertEq "assumption unknown" posX Nothing
  expectLeft =<< S.assumption x "no_such_fact"

  eE <- right =<< S.exp1
  eText <- strOf eE
  assertEq "exp1" eText "E"
  iE <- right =<< S.imaginaryUnit
  iPi <- right =<< S.mul [iE, piE]
  expIPi <- right =<< S.exp iPi
  expIPiText <- strOf expIPi
  assertEq "exp(i*pi)" expIPiText "-1"
  five <- right =<< S.integer 5
  fact5 <- right =<< S.factorial five
  fact5Text <- strOf fact5
  assertEq "factorial" fact5Text "120"

  notX <- right =<< S.notE x
  notXText <- strOf notX
  assertEq "not" notXText "~x"
  imp <- right =<< S.implies x y
  cnf <- right =<< S.toCNF imp False False
  cnfText <- strOf cnf
  assertEq "cnf" cnfText "y | ~x"
  xorXY <- right =<< S.xorE [x, y]
  gateCount <- right =<< S.gateInputCount xorXY
  assertEq "gateinputcount" gateCount 2
  notY <- right =<< S.notE y
  clause1 <- right =<< S.orE [x, y]
  clause2 <- right =<< S.orE [x, notY]
  formula <- right =<< S.andE [clause1, clause2]
  simplified <- right =<< S.simplifyLogic formula Nothing True False Nothing
  simplifiedText <- strOf simplified
  assertEq "simplify_logic" simplifiedText "x"

  prime10 <- right =<< S.prime 10
  assertEq "prime" prime10 29
  primePi100 <- right =<< S.primePi 100
  assertEq "primepi" primePi100 25
  nextAfter7 <- right =<< S.nextPrime 7 1
  assertEq "nextprime" nextAfter7 11
  prevBefore11 <- right =<< S.prevPrime 11
  assertEq "prevprime" prevBefore11 7
  primorial5 <- right =<< S.primorial 5 True
  assertEq "primorial" primorial5 2310
  primorial10n <- right =<< S.primorial 10 False
  assertEq "primorial n" primorial10n 210
  isPrime97 <- right =<< S.isPrime 97
  assertEq "isprime" isPrime97 True
  factors360 <- right =<< S.factorInt 360
  assertEq "factorint" factors360 [(2, 3), (3, 2), (5, 1)]
  divisors12 <- right =<< S.divisors 12
  assertEq "divisors" divisors12 [1, 2, 3, 4, 6, 12]
  totient12 <- right =<< S.totient 12
  assertEq "totient" totient12 4
  mobius30 <- right =<< S.mobius 30
  assertEq "mobius" mobius30 (-1)
  symResidue <- right =<< S.symmetricResidue 4 6
  assertEq "symmetric_residue" symResidue (-2)
  crtResult <- right =<< S.crt [6, 10] [4, 6] False True
  assertEq "crt" crtResult (Just (16, 30))
  crtNone <- right =<< S.crt [12, 6] [3, 4] False True
  assertEq "crt none" crtNone Nothing
  legendre <- right =<< S.legendreSymbol 3 7
  assertEq "legendre" legendre (-1)
  jacobi <- right =<< S.jacobiSymbol 2 15
  assertEq "jacobi" jacobi 1
  expectLeft =<< S.prime 0

  putStrLn "symcpp Haskell binding tests passed"
