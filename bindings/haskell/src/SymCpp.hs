-- Safe(-ish) Haskell FFI bindings over the SymC++ C ABI.
module SymCpp
  ( SymError(..),
    Expr,
    ParseFlag(..),
    ExpandOptions(..),
    defaultExpandOptions,
    -- * Expressions
    symbol,
    integer,
    rational,
    imaginaryUnit,
    exp1,
    pi,
    zoo,
    exp,
    log,
    factorial,
    subfactorial,
    factorial2,
    risingFactorial,
    fallingFactorial,
    binomial,
    add,
    mul,
    pow,
    sub,
    divide,
    neg,
    sympify,
    parseExpr,
    parseExprEx,
    toString,
    toSRepr,
    toLaTeX,
    evalf,
    expand,
    expandWithOptions,
    expandMul,
    expandMultinomial,
    expandLog,
    expandPowerBase,
    expandPowerExp,
    expandFunc,
    assumption,
    -- * Boolean logic
    booleanTrue,
    booleanFalse,
    asBoolean,
    notE,
    andE,
    orE,
    xorE,
    nandE,
    norE,
    xnorE,
    exclusiveE,
    implies,
    equivalent,
    ite,
    isLiteral,
    isNNF,
    isCNF,
    isDNF,
    isANF,
    toNNF,
    toCNF,
    toDNF,
    toANF,
    eliminateImplications,
    simplifyLogic,
    gateInputCount,
    -- * Number theory
    prime,
    primePi,
    nextPrime,
    prevPrime,
    primorial,
    isPrime,
    factorInt,
    divisors,
    totient,
    mobius,
    symmetricResidue,
    crt,
    legendreSymbol,
    jacobiSymbol,
    -- * Diagnostics
    statusMessage,
  )
where

import Prelude hiding (exp, log, pi)
import Control.Monad (when)
import Data.Bits ((.&.), (.|.), shiftL, shiftR)
import Data.Char (chr, ord)
import Data.Int (Int64)
import Data.Word (Word8)
import Foreign.C.Types
  ( CInt (..),
    CLLong (..),
    CSize (..),
    CUInt (..),
  )
import Foreign.C.String (CString)
import Foreign.ForeignPtr (ForeignPtr, newForeignPtr, withForeignPtr)
import Foreign.Marshal.Alloc (alloca, allocaBytesAligned)
import Foreign.Marshal.Array (allocaArray, peekArray, pokeArray, withArray)
import Foreign.Ptr (FunPtr, Ptr, castPtr, nullPtr)
import Foreign.Storable (peek, poke, pokeByteOff, sizeOf)
import System.IO.Unsafe (unsafePerformIO)

data SymExpr

newtype Expr = Expr (ForeignPtr SymExpr)

data SymError = SymError
  { errorStatus :: Int,
    errorMessage :: String
  }
  deriving (Eq, Show)

-- The C ABI exchanges NUL-terminated UTF-8 bytes.  The locale-dependent
-- Foreign.C.String helpers are deliberately avoided so that non-ASCII symbols
-- and messages round-trip regardless of the process locale.
foreign import ccall unsafe "strlen" c_strlen :: CString -> IO CSize

withUtf8CString :: String -> (CString -> IO a) -> IO a
withUtf8CString s f = do
  let bytes = encodeUtf8 s ++ [0]
  allocaArray (length bytes) $ \ptr -> do
    pokeArray ptr bytes
    f (castPtr ptr)

peekUtf8CString :: CString -> IO String
peekUtf8CString ptr
  | ptr == nullPtr = pure ""
  | otherwise = do
      len <- c_strlen ptr
      bytes <- peekArray (fromIntegral len) (castPtr ptr :: Ptr Word8)
      pure (decodeUtf8 bytes)

encodeUtf8 :: String -> [Word8]
encodeUtf8 = concatMap encodeChar
  where
    encodeChar c
      | o < 0x80 = [fromIntegral o]
      | o < 0x800 =
          [ 0xC0 .|. fromIntegral (o `shiftR` 6),
            0x80 .|. fromIntegral (o .&. 0x3F) ]
      | o < 0x10000 =
          [ 0xE0 .|. fromIntegral (o `shiftR` 12),
            0x80 .|. fromIntegral ((o `shiftR` 6) .&. 0x3F),
            0x80 .|. fromIntegral (o .&. 0x3F) ]
      | otherwise =
          [ 0xF0 .|. fromIntegral (o `shiftR` 18),
            0x80 .|. fromIntegral ((o `shiftR` 12) .&. 0x3F),
            0x80 .|. fromIntegral ((o `shiftR` 6) .&. 0x3F),
            0x80 .|. fromIntegral (o .&. 0x3F) ]
      where
        o = ord c

decodeUtf8 :: [Word8] -> String
decodeUtf8 = go
  where
    go [] = []
    go (b : rest)
      | b < 0x80 = chr (fromIntegral b) : go rest
      | b .&. 0xE0 == 0xC0 =
          case takeCont 1 (fromIntegral (b .&. 0x1F)) rest of
            Just (cp, rest') -> chr cp : go rest'
            Nothing -> '\xFFFD' : go rest
      | b .&. 0xF0 == 0xE0 =
          case takeCont 2 (fromIntegral (b .&. 0x0F)) rest of
            Just (cp, rest') -> chr cp : go rest'
            Nothing -> '\xFFFD' : go rest
      | b .&. 0xF8 == 0xF0 =
          case takeCont 3 (fromIntegral (b .&. 0x07)) rest of
            Just (cp, rest') -> chr cp : go rest'
            Nothing -> '\xFFFD' : go rest
      | otherwise = '\xFFFD' : go rest

    takeCont :: Int -> Int -> [Word8] -> Maybe (Int, [Word8])
    takeCont 0 acc bs = Just (acc, bs)
    takeCont n acc (c : cs)
      | c .&. 0xC0 == 0x80 =
          takeCont (n - 1)
            ((acc `shiftL` 6) .|. fromIntegral (c .&. 0x3F)) cs
      | otherwise = Nothing
    takeCont _ _ [] = Nothing

data ParseFlag
  = ParseImplicit
  | ParseConvertXor
  | ParseRational
  deriving (Eq, Show, Enum, Bounded)

data ExpandOptions = ExpandOptions
  { optDeep :: Bool,
    optPowerBase :: Bool,
    optPowerExp :: Bool,
    optMul :: Bool,
    optLog :: Bool,
    optMultinomial :: Bool,
    optBasic :: Bool,
    optFunc :: Bool,
    optForce :: Bool,
    optFactor :: Bool,
    optExact :: Bool,
    optFrac :: Bool,
    optNumer :: Bool,
    optDenom :: Bool,
    optModulus :: Maybe Int64
  }
  deriving (Eq, Show)

defaultExpandOptions :: ExpandOptions
defaultExpandOptions =
  ExpandOptions
    { optDeep = True,
      optPowerBase = True,
      optPowerExp = True,
      optMul = True,
      optLog = True,
      optMultinomial = True,
      optBasic = True,
      optFunc = False,
      optForce = False,
      optFactor = False,
      optExact = False,
      optFrac = False,
      optNumer = False,
      optDenom = False,
      optModulus = Nothing
    }

foreign import ccall unsafe "sym_last_status" c_sym_last_status :: IO CInt

foreign import ccall unsafe "sym_status_message" c_sym_status_message :: CInt -> IO CString

foreign import ccall unsafe "sym_expr_free" c_sym_expr_free :: Ptr SymExpr -> IO ()

foreign import ccall unsafe "&sym_expr_free" c_sym_expr_free_finalizer :: FunPtr (Ptr SymExpr -> IO ())

foreign import ccall unsafe "sym_string_free" c_sym_string_free :: CString -> IO ()

foreign import ccall unsafe "sym_symbol" c_sym_symbol :: CString -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_integer" c_sym_integer :: CLLong -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_rational" c_sym_rational :: CLLong -> CLLong -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_imaginary_unit" c_sym_imaginary_unit :: IO (Ptr SymExpr)

foreign import ccall unsafe "sym_exp1" c_sym_exp1 :: IO (Ptr SymExpr)

foreign import ccall unsafe "sym_pi" c_sym_pi :: IO (Ptr SymExpr)

foreign import ccall unsafe "sym_zoo" c_sym_zoo :: IO (Ptr SymExpr)

foreign import ccall unsafe "sym_exp" c_sym_exp :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_log" c_sym_log :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_factorial" c_sym_factorial :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_subfactorial" c_sym_subfactorial :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_factorial2" c_sym_factorial2 :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_rising_factorial" c_sym_rising_factorial :: Ptr SymExpr -> Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_falling_factorial" c_sym_falling_factorial :: Ptr SymExpr -> Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_binomial" c_sym_binomial :: Ptr SymExpr -> Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_add" c_sym_add :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_mul" c_sym_mul :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_pow" c_sym_pow :: Ptr SymExpr -> Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_evalf" c_sym_evalf :: Ptr SymExpr -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand" c_sym_expand :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand_with_options" c_sym_expand_with_options :: Ptr SymExpr -> Ptr () -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand_mul" c_sym_expand_mul :: Ptr SymExpr -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand_multinomial" c_sym_expand_multinomial :: Ptr SymExpr -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand_log" c_sym_expand_log :: Ptr SymExpr -> CInt -> CInt -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand_power_base" c_sym_expand_power_base :: Ptr SymExpr -> CInt -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand_power_exp" c_sym_expand_power_exp :: Ptr SymExpr -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_expand_func" c_sym_expand_func :: Ptr SymExpr -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_sympify" c_sym_sympify :: CString -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_parse_expr" c_sym_parse_expr :: CString -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_parse_expr_ex" c_sym_parse_expr_ex :: CString -> CUInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_str" c_sym_str :: Ptr SymExpr -> IO CString

foreign import ccall unsafe "sym_srepr" c_sym_srepr :: Ptr SymExpr -> IO CString

foreign import ccall unsafe "sym_latex" c_sym_latex :: Ptr SymExpr -> IO CString

foreign import ccall unsafe "sym_assumption" c_sym_assumption :: Ptr SymExpr -> CString -> IO CInt

foreign import ccall unsafe "sym_boolean_true" c_sym_boolean_true :: IO (Ptr SymExpr)

foreign import ccall unsafe "sym_boolean_false" c_sym_boolean_false :: IO (Ptr SymExpr)

foreign import ccall unsafe "sym_as_boolean" c_sym_as_boolean :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_not" c_sym_not :: Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_and" c_sym_and :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_or" c_sym_or :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_xor" c_sym_xor :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_nand" c_sym_nand :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_nor" c_sym_nor :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_xnor" c_sym_xnor :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_exclusive" c_sym_exclusive :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_implies" c_sym_implies :: Ptr SymExpr -> Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_equivalent" c_sym_equivalent :: Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_ite" c_sym_ite :: Ptr SymExpr -> Ptr SymExpr -> Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_is_literal" c_sym_is_literal :: Ptr SymExpr -> IO CInt

foreign import ccall unsafe "sym_is_nnf" c_sym_is_nnf :: Ptr SymExpr -> CInt -> IO CInt

foreign import ccall unsafe "sym_is_cnf" c_sym_is_cnf :: Ptr SymExpr -> IO CInt

foreign import ccall unsafe "sym_is_dnf" c_sym_is_dnf :: Ptr SymExpr -> IO CInt

foreign import ccall unsafe "sym_is_anf" c_sym_is_anf :: Ptr SymExpr -> IO CInt

foreign import ccall unsafe "sym_to_nnf" c_sym_to_nnf :: Ptr SymExpr -> CInt -> CString -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_to_cnf" c_sym_to_cnf :: Ptr SymExpr -> CInt -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_to_dnf" c_sym_to_dnf :: Ptr SymExpr -> CInt -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_to_anf" c_sym_to_anf :: Ptr SymExpr -> CInt -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_eliminate_implications" c_sym_eliminate_implications :: Ptr SymExpr -> CString -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_simplify_logic" c_sym_simplify_logic :: Ptr SymExpr -> CString -> CInt -> CInt -> Ptr SymExpr -> IO (Ptr SymExpr)

foreign import ccall unsafe "sym_gateinputcount" c_sym_gateinputcount :: Ptr SymExpr -> IO CLLong

foreign import ccall unsafe "sym_ntheory_prime" c_sym_ntheory_prime :: CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_primepi" c_sym_ntheory_primepi :: CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_nextprime" c_sym_ntheory_nextprime :: CLLong -> CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_prevprime" c_sym_ntheory_prevprime :: CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_primorial" c_sym_ntheory_primorial :: CLLong -> CInt -> IO CLLong

foreign import ccall unsafe "sym_ntheory_isprime" c_sym_ntheory_isprime :: CLLong -> IO CInt

foreign import ccall unsafe "sym_ntheory_factorint" c_sym_ntheory_factorint :: CLLong -> Ptr CLLong -> Ptr CLLong -> CSize -> IO CLLong

foreign import ccall unsafe "sym_ntheory_divisors" c_sym_ntheory_divisors :: CLLong -> Ptr CLLong -> CSize -> IO CLLong

foreign import ccall unsafe "sym_ntheory_totient" c_sym_ntheory_totient :: CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_mobius" c_sym_ntheory_mobius :: CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_symmetric_residue" c_sym_ntheory_symmetric_residue :: CLLong -> CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_crt" c_sym_ntheory_crt :: Ptr CLLong -> Ptr CLLong -> CSize -> CInt -> CInt -> Ptr CLLong -> Ptr CLLong -> IO CInt

foreign import ccall unsafe "sym_ntheory_legendre_symbol" c_sym_ntheory_legendre_symbol :: CLLong -> CLLong -> IO CLLong

foreign import ccall unsafe "sym_ntheory_jacobi_symbol" c_sym_ntheory_jacobi_symbol :: CLLong -> CLLong -> IO CLLong

boolC :: Bool -> CInt
boolC b = if b then 1 else 0

rawMessage :: CInt -> IO String
rawMessage st = do
  p <- c_sym_status_message st
  if p == nullPtr then pure "unknown error" else peekUtf8CString p

statusMessage :: Int -> IO String
statusMessage = rawMessage . fromIntegral

mkError :: CInt -> IO SymError
mkError st = do
  msg <- rawMessage st
  pure (SymError (fromIntegral st) msg)

mkExpr :: IO (Ptr SymExpr) -> IO (Either SymError Expr)
mkExpr act = do
  p <- act
  st <- c_sym_last_status
  if st /= 0
    then do
      err <- mkError st
      when (p /= nullPtr) (c_sym_expr_free p)
      pure (Left err)
    else
      if p == nullPtr
        then pure (Left (SymError 5 "SymC++ returned a null expression"))
        else do
          fp <- newForeignPtr c_sym_expr_free_finalizer p
          pure (Right (Expr fp))

withExpr :: Expr -> (Ptr SymExpr -> IO a) -> IO a
withExpr (Expr fp) action = withForeignPtr fp action

withExprs :: [Expr] -> ([Ptr SymExpr] -> IO a) -> IO a
withExprs [] f = f []
withExprs (Expr fp : rest) f =
  withForeignPtr fp $ \p -> withExprs rest $ \ps -> f (p : ps)

nary :: (Ptr (Ptr SymExpr) -> CSize -> IO (Ptr SymExpr)) -> [Expr] -> IO (Either SymError Expr)
nary fn es =
  withExprs es $ \ps ->
    withArray ps $ \arr ->
      mkExpr (fn arr (fromIntegral (length ps)))

unary :: (Ptr SymExpr -> IO (Ptr SymExpr)) -> Expr -> IO (Either SymError Expr)
unary fn e = withExpr e $ \p -> mkExpr (fn p)

binary :: (Ptr SymExpr -> Ptr SymExpr -> IO (Ptr SymExpr)) -> Expr -> Expr -> IO (Either SymError Expr)
binary fn a b = withExpr a $ \pa -> withExpr b $ \pb -> mkExpr (fn pa pb)

symbol :: String -> IO (Either SymError Expr)
symbol name = withUtf8CString name $ \c -> mkExpr (c_sym_symbol c)

integer :: Int64 -> IO (Either SymError Expr)
integer v = mkExpr (c_sym_integer (fromIntegral v))

rational :: Int64 -> Int64 -> IO (Either SymError Expr)
rational p q = mkExpr (c_sym_rational (fromIntegral p) (fromIntegral q))

imaginaryUnit :: IO (Either SymError Expr)
imaginaryUnit = mkExpr c_sym_imaginary_unit

exp1 :: IO (Either SymError Expr)
exp1 = mkExpr c_sym_exp1

pi :: IO (Either SymError Expr)
pi = mkExpr c_sym_pi

zoo :: IO (Either SymError Expr)
zoo = mkExpr c_sym_zoo

exp :: Expr -> IO (Either SymError Expr)
exp = unary c_sym_exp

log :: Expr -> IO (Either SymError Expr)
log = unary c_sym_log

factorial :: Expr -> IO (Either SymError Expr)
factorial = unary c_sym_factorial

subfactorial :: Expr -> IO (Either SymError Expr)
subfactorial = unary c_sym_subfactorial

factorial2 :: Expr -> IO (Either SymError Expr)
factorial2 = unary c_sym_factorial2

risingFactorial :: Expr -> Expr -> IO (Either SymError Expr)
risingFactorial = binary c_sym_rising_factorial

fallingFactorial :: Expr -> Expr -> IO (Either SymError Expr)
fallingFactorial = binary c_sym_falling_factorial

binomial :: Expr -> Expr -> IO (Either SymError Expr)
binomial = binary c_sym_binomial

add :: [Expr] -> IO (Either SymError Expr)
add = nary c_sym_add

mul :: [Expr] -> IO (Either SymError Expr)
mul = nary c_sym_mul

pow :: Expr -> Expr -> IO (Either SymError Expr)
pow = binary c_sym_pow

-- | a - b implemented through the C ABI add/mul/pow primitives.
sub :: Expr -> Expr -> IO (Either SymError Expr)
sub a b = do
  m <- integer (-1)
  case m of
    Left err -> pure (Left err)
    Right minusOne -> do
      negB <- mul [b, minusOne]
      case negB of
        Left err -> pure (Left err)
        Right nb -> add [a, nb]

-- | a / b implemented as a * b^(-1).
divide :: Expr -> Expr -> IO (Either SymError Expr)
divide a b = do
  m <- integer (-1)
  case m of
    Left err -> pure (Left err)
    Right minusOne -> do
      inv <- pow b minusOne
      case inv of
        Left err -> pure (Left err)
        Right ib -> mul [a, ib]

neg :: Expr -> IO (Either SymError Expr)
neg a = do
  m <- integer (-1)
  case m of
    Left err -> pure (Left err)
    Right minusOne -> mul [a, minusOne]

sympify :: String -> IO (Either SymError Expr)
sympify text = withUtf8CString text $ \c -> mkExpr (c_sym_sympify c)

parseExpr :: String -> IO (Either SymError Expr)
parseExpr text = withUtf8CString text $ \c -> mkExpr (c_sym_parse_expr c)

flagsToBits :: [ParseFlag] -> CUInt
flagsToBits = foldr step 0
  where
    step ParseImplicit acc = acc .|. 1
    step ParseConvertXor acc = acc .|. 2
    step ParseRational acc = acc .|. 4

parseExprEx :: String -> [ParseFlag] -> IO (Either SymError Expr)
parseExprEx text flags =
  withUtf8CString text $ \c -> mkExpr (c_sym_parse_expr_ex c (flagsToBits flags))

takeString :: IO CString -> IO (Either SymError String)
takeString act = do
  p <- act
  st <- c_sym_last_status
  if st /= 0
    then do
      err <- mkError st
      when (p /= nullPtr) (c_sym_string_free p)
      pure (Left err)
    else
      if p == nullPtr
        then pure (Left (SymError 5 "SymC++ returned a null string"))
        else do
          s <- peekUtf8CString p
          c_sym_string_free p
          pure (Right s)

toString :: Expr -> IO (Either SymError String)
toString e = withExpr e $ \p -> takeString (c_sym_str p)

toSRepr :: Expr -> IO (Either SymError String)
toSRepr e = withExpr e $ \p -> takeString (c_sym_srepr p)

toLaTeX :: Expr -> IO (Either SymError String)
toLaTeX e = withExpr e $ \p -> takeString (c_sym_latex p)

evalf :: Expr -> Int -> IO (Either SymError Expr)
evalf e n
  | n < 1 = pure (Left (SymError 1 "evalf digits must be >= 1"))
  | otherwise = withExpr e $ \p -> mkExpr (c_sym_evalf p (fromIntegral n))

expand :: Expr -> IO (Either SymError Expr)
expand = unary c_sym_expand

withRawOptions :: ExpandOptions -> (Ptr () -> IO a) -> IO a
withRawOptions o action = do
  let intSize = sizeOf (0 :: CInt)
      alignLL = sizeOf (0 :: CLLong) -- natural alignment equals size on supported targets
      llOff = ((15 * intSize + alignLL - 1) `div` alignLL) * alignLL
      total = llOff + sizeOf (0 :: CLLong)
  allocaBytesAligned total alignLL $ \raw -> do
    let pokeFlag :: Int -> Bool -> IO ()
        pokeFlag idx flag = pokeByteOff raw (idx * intSize) (if flag then 1 else 0 :: CInt)
    pokeFlag 0 (optDeep o)
    pokeFlag 1 (optPowerBase o)
    pokeFlag 2 (optPowerExp o)
    pokeFlag 3 (optMul o)
    pokeFlag 4 (optLog o)
    pokeFlag 5 (optMultinomial o)
    pokeFlag 6 (optBasic o)
    pokeFlag 7 (optFunc o)
    pokeFlag 8 (optForce o)
    pokeFlag 9 (optFactor o)
    pokeFlag 10 (optExact o)
    pokeFlag 11 (optFrac o)
    pokeFlag 12 (optNumer o)
    pokeFlag 13 (optDenom o)
    case optModulus o of
      Nothing -> do
        pokeFlag 14 False
        pokeByteOff raw llOff (0 :: CLLong)
      Just m -> do
        pokeFlag 14 True
        pokeByteOff raw llOff (fromIntegral m :: CLLong)
    action raw

expandWithOptions :: Expr -> ExpandOptions -> IO (Either SymError Expr)
expandWithOptions e o =
  withExpr e $ \p -> withRawOptions o $ \raw -> mkExpr (c_sym_expand_with_options p raw)

expandMul :: Expr -> Bool -> IO (Either SymError Expr)
expandMul e deep = withExpr e $ \p -> mkExpr (c_sym_expand_mul p (boolC deep))

expandMultinomial :: Expr -> Bool -> IO (Either SymError Expr)
expandMultinomial e deep = withExpr e $ \p -> mkExpr (c_sym_expand_multinomial p (boolC deep))

expandLog :: Expr -> Bool -> Bool -> Bool -> IO (Either SymError Expr)
expandLog e deep force factor =
  withExpr e $ \p ->
    mkExpr (c_sym_expand_log p (boolC deep) (boolC force) (boolC factor))

expandPowerBase :: Expr -> Bool -> Bool -> IO (Either SymError Expr)
expandPowerBase e deep force =
  withExpr e $ \p -> mkExpr (c_sym_expand_power_base p (boolC deep) (boolC force))

expandPowerExp :: Expr -> Bool -> IO (Either SymError Expr)
expandPowerExp e deep = withExpr e $ \p -> mkExpr (c_sym_expand_power_exp p (boolC deep))

expandFunc :: Expr -> Bool -> IO (Either SymError Expr)
expandFunc e deep = withExpr e $ \p -> mkExpr (c_sym_expand_func p (boolC deep))

assumption :: Expr -> String -> IO (Either SymError (Maybe Bool))
assumption e fact =
  withExpr e $ \p ->
    withUtf8CString fact $ \c -> do
      value <- c_sym_assumption p c
      st <- c_sym_last_status
      if st /= 0
        then Left <$> mkError st
        else
          case value of
            1 -> pure (Right (Just True))
            0 -> pure (Right (Just False))
            -1 -> pure (Right Nothing)
            _ -> pure (Left (SymError 5 "unexpected assumption tri-state"))

booleanTrue :: IO (Either SymError Expr)
booleanTrue = mkExpr c_sym_boolean_true

booleanFalse :: IO (Either SymError Expr)
booleanFalse = mkExpr c_sym_boolean_false

asBoolean :: Expr -> IO (Either SymError Expr)
asBoolean = unary c_sym_as_boolean

notE :: Expr -> IO (Either SymError Expr)
notE = unary c_sym_not

andE, orE, xorE, nandE, norE, xnorE, exclusiveE, equivalent :: [Expr] -> IO (Either SymError Expr)
andE = nary c_sym_and

orE = nary c_sym_or

xorE = nary c_sym_xor

nandE = nary c_sym_nand

norE = nary c_sym_nor

xnorE = nary c_sym_xnor

exclusiveE = nary c_sym_exclusive

equivalent = nary c_sym_equivalent

implies :: Expr -> Expr -> IO (Either SymError Expr)
implies = binary c_sym_implies

ite :: Expr -> Expr -> Expr -> IO (Either SymError Expr)
ite c a b =
  withExpr c $ \pc ->
    withExpr a $ \pa ->
      withExpr b $ \pb -> mkExpr (c_sym_ite pc pa pb)

predBool :: IO CInt -> IO (Either SymError Bool)
predBool act = do
  r <- act
  st <- c_sym_last_status
  if st /= 0
    then Left <$> mkError st
    else
      if r < 0
        then pure (Left (SymError 1 "invalid boolean predicate input"))
        else pure (Right (r /= 0))

isLiteral :: Expr -> IO (Either SymError Bool)
isLiteral e = withExpr e $ \p -> predBool (c_sym_is_literal p)

isNNF :: Expr -> Bool -> IO (Either SymError Bool)
isNNF e simplify = withExpr e $ \p -> predBool (c_sym_is_nnf p (boolC simplify))

isCNF :: Expr -> IO (Either SymError Bool)
isCNF e = withExpr e $ \p -> predBool (c_sym_is_cnf p)

isDNF :: Expr -> IO (Either SymError Bool)
isDNF e = withExpr e $ \p -> predBool (c_sym_is_dnf p)

isANF :: Expr -> IO (Either SymError Bool)
isANF e = withExpr e $ \p -> predBool (c_sym_is_anf p)

maybeCString :: Maybe String -> (CString -> IO a) -> IO a
maybeCString Nothing f = f nullPtr
maybeCString (Just s) f = withUtf8CString s f

toNNF :: Expr -> Bool -> Maybe String -> IO (Either SymError Expr)
toNNF e simplify form =
  withExpr e $ \p ->
    maybeCString form $ \cs -> mkExpr (c_sym_to_nnf p (boolC simplify) cs)

toCNF :: Expr -> Bool -> Bool -> IO (Either SymError Expr)
toCNF e simplify force =
  withExpr e $ \p -> mkExpr (c_sym_to_cnf p (boolC simplify) (boolC force))

toDNF :: Expr -> Bool -> Bool -> IO (Either SymError Expr)
toDNF e simplify force =
  withExpr e $ \p -> mkExpr (c_sym_to_dnf p (boolC simplify) (boolC force))

toANF :: Expr -> Bool -> IO (Either SymError Expr)
toANF e deep = withExpr e $ \p -> mkExpr (c_sym_to_anf p (boolC deep))

eliminateImplications :: Expr -> Maybe String -> IO (Either SymError Expr)
eliminateImplications e form =
  withExpr e $ \p ->
    maybeCString form $ \cs -> mkExpr (c_sym_eliminate_implications p cs)

simplifyLogic :: Expr -> Maybe String -> Bool -> Bool -> Maybe Expr -> IO (Either SymError Expr)
simplifyLogic e form deep force dontcare =
  withExpr e $ \p ->
    maybeCString form $ \cs ->
      case dontcare of
        Nothing -> mkExpr (c_sym_simplify_logic p cs (boolC deep) (boolC force) nullPtr)
        Just d -> withExpr d $ \pd -> mkExpr (c_sym_simplify_logic p cs (boolC deep) (boolC force) pd)

gateInputCount :: Expr -> IO (Either SymError Int64)
gateInputCount e =
  withExpr e $ \p -> do
    r <- c_sym_gateinputcount p
    st <- c_sym_last_status
    if st /= 0
      then Left <$> mkError st
      else
        if r < 0
          then pure (Left (SymError 1 "invalid gateinputcount input"))
          else pure (Right (fromIntegral r))

number :: IO CLLong -> IO (Either SymError Int64)
number act = do
  r <- act
  st <- c_sym_last_status
  if st /= 0
    then Left <$> mkError st
    else pure (Right (fromIntegral r))

prime :: Int64 -> IO (Either SymError Int64)
prime n = number (c_sym_ntheory_prime (fromIntegral n))

primePi :: Int64 -> IO (Either SymError Int64)
primePi n = number (c_sym_ntheory_primepi (fromIntegral n))

nextPrime :: Int64 -> Int64 -> IO (Either SymError Int64)
nextPrime n ith = number (c_sym_ntheory_nextprime (fromIntegral n) (fromIntegral ith))

prevPrime :: Int64 -> IO (Either SymError Int64)
prevPrime n = number (c_sym_ntheory_prevprime (fromIntegral n))

primorial :: Int64 -> Bool -> IO (Either SymError Int64)
primorial n nth = number (c_sym_ntheory_primorial (fromIntegral n) (boolC nth))

isPrime :: Int64 -> IO (Either SymError Bool)
isPrime n = predBool (c_sym_ntheory_isprime (fromIntegral n))

factorInt :: Int64 -> IO (Either SymError [(Int64, Int64)])
factorInt n = do
  count <- c_sym_ntheory_factorint (fromIntegral n) nullPtr nullPtr 0
  st <- c_sym_last_status
  if st /= 0 || count < 0
    then
      if st /= 0
        then Left <$> mkError st
        else pure (Left (SymError 1 "factorint failed"))
    else
      if count == 0
        then pure (Right [])
        else
          allocaArray (fromIntegral count) $ \primes ->
            allocaArray (fromIntegral count) $ \exps -> do
              got <- c_sym_ntheory_factorint (fromIntegral n) primes exps (fromIntegral count)
              st2 <- c_sym_last_status
              if st2 /= 0 || got < 0
                then
                  if st2 /= 0
                    then Left <$> mkError st2
                    else pure (Left (SymError 1 "factorint failed"))
                else do
                  ps <- peekArray (fromIntegral got) primes
                  es <- peekArray (fromIntegral got) exps
                  pure (Right (zip (map fromIntegral ps) (map fromIntegral es)))

divisors :: Int64 -> IO (Either SymError [Int64])
divisors n = do
  count <- c_sym_ntheory_divisors (fromIntegral n) nullPtr 0
  st <- c_sym_last_status
  if st /= 0 || count < 0
    then
      if st /= 0
        then Left <$> mkError st
        else pure (Left (SymError 1 "divisors failed"))
    else
      if count == 0
        then pure (Right [])
        else
          allocaArray (fromIntegral count) $ \out -> do
            got <- c_sym_ntheory_divisors (fromIntegral n) out (fromIntegral count)
            st2 <- c_sym_last_status
            if st2 /= 0 || got < 0
              then
                if st2 /= 0
                  then Left <$> mkError st2
                  else pure (Left (SymError 1 "divisors failed"))
              else do
                vals <- peekArray (fromIntegral got) out
                pure (Right (map fromIntegral vals))

totient :: Int64 -> IO (Either SymError Int64)
totient n = number (c_sym_ntheory_totient (fromIntegral n))

mobius :: Int64 -> IO (Either SymError Int64)
mobius n = number (c_sym_ntheory_mobius (fromIntegral n))

symmetricResidue :: Int64 -> Int64 -> IO (Either SymError Int64)
symmetricResidue a m =
  number (c_sym_ntheory_symmetric_residue (fromIntegral a) (fromIntegral m))

crt :: [Int64] -> [Int64] -> Bool -> Bool -> IO (Either SymError (Maybe (Int64, Int64)))
crt moduli residues symmetric check
  | length moduli /= length residues =
      pure (Left (SymError 1 "moduli and residues must have the same length"))
  | otherwise =
      withArray (map fromIntegral moduli) $ \mods ->
        withArray (map fromIntegral residues) $ \ress ->
          alloca $ \outR ->
            alloca $ \outM -> do
              poke outR (0 :: CLLong)
              poke outM (0 :: CLLong)
              status <-
                c_sym_ntheory_crt
                  mods
                  ress
                  (fromIntegral (length moduli))
                  (boolC symmetric)
                  (boolC check)
                  outR
                  outM
              st <- c_sym_last_status
              if st /= 0 || status < 0
                then
                  if st /= 0
                    then Left <$> mkError st
                    else pure (Left (SymError 1 "crt failed"))
                else
                  if status == 0
                    then pure (Right Nothing)
                    else do
                      r <- peek outR
                      m <- peek outM
                      pure (Right (Just (fromIntegral r, fromIntegral m)))

legendreSymbol :: Int64 -> Int64 -> IO (Either SymError Int64)
legendreSymbol a p =
  number (c_sym_ntheory_legendre_symbol (fromIntegral a) (fromIntegral p))

jacobiSymbol :: Int64 -> Int64 -> IO (Either SymError Int64)
jacobiSymbol m n =
  number (c_sym_ntheory_jacobi_symbol (fromIntegral m) (fromIntegral n))

-- Keep the imported helper in scope for callers that want a pure display.
_exprPreview :: Expr -> String
_exprPreview e = unsafePerformIO $ do
  r <- toString e
  pure (either errorMessage id r)
{-# NOINLINE _exprPreview #-}
