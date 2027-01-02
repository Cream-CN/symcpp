module Main (main) where

import qualified SymCpp as S

right :: Show e => Either e a -> IO a
right (Right x) = pure x
right (Left e) = error (show e)

main :: IO ()
main = do
  x <- right =<< S.symbol "x"
  one <- right =<< S.integer 1
  two <- right =<< S.integer 2
  sumE <- right =<< S.add [x, one]
  expr <- right =<< S.pow sumE two
  expanded <- right =<< S.expand expr
  exprText <- right =<< S.toString expr
  expandedText <- right =<< S.toString expanded
  latexText <- right =<< S.toLaTeX expanded
  putStrLn ("expr = " ++ exprText)
  putStrLn ("expanded = " ++ expandedText)
  putStrLn ("latex = " ++ latexText)
  piE <- right =<< S.pi
  pi20 <- right =<< S.evalf piE 20
  pi20Text <- right =<< S.toString pi20
  putStrLn ("pi(20) = " ++ pi20Text)
  factors <- right =<< S.factorInt 360
  putStrLn ("factorint(360) = " ++ show factors)
