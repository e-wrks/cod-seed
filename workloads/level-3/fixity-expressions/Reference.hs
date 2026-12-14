{- cabal:
build-depends: base, bytestring, containers, text, transformers, megaparsec == 9.8.3, parser-combinators == 1.3.0
-}
module Main (main) where

import Control.Applicative (empty, many, (<|>))
import Control.Monad (void)
import Control.Monad.Combinators.Expr (Operator (..), makeExprParser)
import Control.Monad.Trans.Class (lift)
import Control.Monad.Trans.Writer.Strict (Writer, runWriter, tell)
import Data.ByteString.Char8 (ByteString)
import qualified Data.ByteString.Char8 as Bytes
import Data.Function (on)
import Data.List (groupBy, sortOn)
import qualified Data.List.NonEmpty as NonEmpty
import Data.Ord (Down (..))
import qualified Data.Set as Set
import qualified Data.Text.Encoding as Text
import Data.Void (Void)
import Data.Word (Word8)
import System.Environment (getArgs)
import System.Exit (die)
import Text.Megaparsec
    ( ErrorItem (..), ParseError (..), ParsecT, bundleErrors, eof, errorBundlePretty, getInput, getOffset
    , hidden, label, lookAhead, manyTill, notFollowedBy, parseError, registerParseError, runParser, runParserT
    , optional, satisfy, sepBy, single, takeWhile1P, takeWhileP, try, withRecovery
    )
import Text.Megaparsec.Byte (string)
import qualified Text.Megaparsec.Byte.Lexer as Lexer

type Parser m = ParsecT Void ByteString m

data Span = Span Int Int deriving (Show)

data Expr
    = Name Span ByteString
    | Missing Span
    | Quoted Span ByteString
    | Call Span Span ByteString [Expr]
    | Group Span Expr
    | Binary Span Char Expr Expr
    deriving (Show)

data Declaration = Cost Span ByteString Expr deriving (Show)

data Entry = Accepted Declaration | Recovered (ParseError ByteString Void)

data ToolingRoot = CostRoot Declaration | Return Span Expr deriving (Show)
type ToolingParser = Parser (Writer [ToolingRoot])

data Associativity = Leftward | Rightward | Neither

data Fixity = Fixity Char Int Associativity

fixities :: Bool -> [Fixity]
fixities flipped =
    [ Fixity '<' 1 Neither
    , Fixity '+' (if flipped then 3 else 2) Leftward
    , Fixity '*' (if flipped then 2 else 3) Leftward
    , Fixity '^' 4 Rightward
    ]

rank :: Fixity -> Int
rank (Fixity _ precedence _) = precedence

exprSpan :: Expr -> Span
exprSpan (Name location _) = location
exprSpan (Missing location) = location
exprSpan (Quoted location _) = location
exprSpan (Call location _ _ _) = location
exprSpan (Group location _) = location
exprSpan (Binary location _ _ _) = location

binary :: Char -> Expr -> Expr -> Expr
binary operator left right = Binary (Span first past) operator left right
  where
    Span first _ = exprSpan left
    Span _ past = exprSpan right

operatorTable :: Monad m => [Fixity] -> [[Operator (Parser m) Expr]]
operatorTable = map (map parseOperator) . groupBy ((==) `on` rank) . sortOn (Down . rank)
  where
    parseOperator (Fixity operator _ associativity) =
        let parse = binary operator <$ lexeme (byte operator)
         in case associativity of
                Leftward -> InfixL parse
                Rightward -> InfixR parse
                Neither -> InfixN parse

ascii :: (Char -> Bool) -> Word8 -> Bool
ascii predicate = predicate . toEnum . fromIntegral

byte :: Monad m => Char -> Parser m Word8
byte = single . fromIntegral . fromEnum

horizontalSpace :: Monad m => Parser m ()
horizontalSpace = Lexer.space horizontal (Lexer.skipLineComment (Bytes.pack "#")) empty
  where
    horizontal = void (takeWhile1P Nothing (ascii (\c -> c == ' ' || c == '\t')))

lexeme :: Monad m => Parser m a -> Parser m a
lexeme parser = parser <* horizontalSpace

spanned :: Monad m => Parser m a -> Parser m (Span, a)
spanned parser = do
    first <- getOffset
    value <- parser
    past <- getOffset
    pure (Span first past, value)

lowercase :: Char -> Bool
lowercase c = 'a' <= c && c <= 'z'

identifierByte :: Bool -> Char -> Bool
identifierByte underscores c = lowercase c || ('0' <= c && c <= '9') || (underscores && c == '_')

identifier :: Monad m => Bool -> Parser m ByteString
identifier underscores = do
    first <- satisfy (ascii lowercase)
    rest <- takeWhileP Nothing (ascii (identifierByte underscores))
    pure (Bytes.cons (toEnum (fromIntegral first)) rest)

termLabel :: NonEmpty.NonEmpty Char
termLabel = 't' NonEmpty.:| "erm"

expression :: Monad m => [Fixity] -> Bool -> Parser m Expr
expression rules underscores = expr
  where
    expr = makeExprParser term (operatorTable rules)
    term = label (NonEmpty.toList termLabel) (grouped <|> quoted <|> atom)
    quoted = uncurry Quoted <$> lexeme (spanned (byte '"' *> (Bytes.concat <$> manyTill quotedPiece closeQuote)))
    closeQuote = label "closing quote" (byte '"')
    quotedPiece = (Bytes.singleton . toEnum . fromIntegral <$> escape) <|> rawPiece
    raw c = c >= ' ' && c /= '"' && c /= '\\'
    rawPiece = do
        bytes <- lookAhead (takeWhile1P (Just "quoted character") (ascii raw))
        case Text.decodeUtf8' bytes of
            Right _ -> string bytes
            Left _ -> do
                void (string (Bytes.take (validPrefix 0 bytes) bytes))
                fail "invalid UTF-8 in quoted text"
    -- On the error path, use the text decoder to find the first invalid scalar.
    validPrefix offset bytes
        | Bytes.null bytes = offset
        | otherwise = case filter (validScalar bytes) [1 .. min 4 (Bytes.length bytes)] of
            width : _ -> validPrefix (offset + width) (Bytes.drop width bytes)
            [] -> offset
    validScalar bytes width = case Text.decodeUtf8' (Bytes.take width bytes) of
        Right _ -> True
        Left _ -> False
    escape = hidden (byte '\\') *> label "escape code"
        (byte '"' <|> byte '\\' <|> (10 <$ byte 'n'))
    atom = do
        (nameSpan@(Span first _), name) <- lexeme (spanned (identifier underscores))
        suffix <- label "call arguments" (optional (call first nameSpan name))
        pure (maybe (Name nameSpan name) id suffix)
    call first nameSpan name = do
        void (lexeme (byte '('))
        arguments <- expr `sepBy` lexeme (byte ',')
        void (label "closing parenthesis" (byte ')'))
        past <- getOffset
        horizontalSpace
        pure (Call (Span first past) nameSpan name arguments)
    grouped = uncurry Group <$> lexeme (spanned (lexeme (byte '(') *> expr <* label "closing parenthesis" (byte ')')))

lineEnd :: Monad m => Parser m ()
lineEnd = label "end of declaration" (void (byte '\n') <|> eof)

keyword :: Monad m => Bool -> ByteString -> Parser m ()
keyword underscores spelling =
    void $ lexeme $ try (string spelling <* notFollowedBy (satisfy (ascii (identifierByte underscores))))

costHead :: Monad m => Bool -> Parser m (Int, ByteString)
costHead underscores = do
    first <- getOffset
    keyword underscores (Bytes.pack "cost")
    name <- lexeme (label "declaration name" (identifier underscores))
    void (lexeme (byte '='))
    pure (first, name)

declaration :: Monad m => Bool -> Parser m Expr -> Parser m Entry
declaration underscores parseExpr = do
    horizontalSpace
    (first, name) <- costHead underscores
    value <- parseExpr
    let Span _ past = exprSpan value
    Accepted (Cost (Span first past) name value) <$ lineEnd

sourceFile :: Monad m => [Fixity] -> Bool -> Parser m [Entry]
sourceFile rules underscores =
    many (notFollowedBy eof *> withRecovery recover (declaration underscores (expression rules underscores))) <* eof
  where
    recover problem = Recovered problem <$ takeWhileP Nothing (ascii (/= '\n')) <* lineEnd

toolingFile :: [Fixity] -> ToolingParser ()
toolingFile rules = void (many (notFollowedBy eof *> withRecovery skipBad statement)) <* eof
  where
    statement = do
        horizontalSpace
        root <- returnLine <|> costLine
        lineEnd
        lift (tell [root])
    returnLine = do
        first <- getOffset
        keyword True (Bytes.pack "return")
        value <- expression rules True
        let Span _ past = exprSpan value
        pure (Return (Span first past) value)
    costLine = do
        (first, name) <- costHead True
        entry <- getOffset
        value <- withRecovery (insertMissing entry) (expression rules True)
        let Span _ past = exprSpan value
        pure (CostRoot (Cost (Span first past) name value))
    insertMissing entry problem = do
        rest <- getInput
        cursor <- getOffset
        case problem of
            TrivialError offset _ expected
                | cursor == entry && offset == entry
                , maybe True ((== '\n') . fst) (Bytes.uncons rest)
                , expected == Set.singleton (Label termLabel) -> do
                    registerParseError problem
                    pure (Missing (Span entry entry))
            _ -> parseError problem
    skipBad problem = do
        registerParseError problem
        void (takeWhileP Nothing (ascii (/= '\n'))) <* lineEnd

describeItem :: ErrorItem Word8 -> String
describeItem EndOfInput = "EOF"
describeItem (Label name) = "label " ++ show (NonEmpty.toList name)
describeItem (Tokens values) = "token " ++ show (NonEmpty.toList values)

describeEntry :: Entry -> String
describeEntry (Accepted value) = show value
describeEntry (Recovered (TrivialError offset unexpected expected)) =
    unwords ["invalid", show offset, show (fmap describeItem unexpected), show (map describeItem (Set.toAscList expected))]
describeEntry (Recovered (FancyError offset issues)) =
    unwords ["invalid", show offset, show (Set.toAscList issues)]

main :: IO ()
main = do
    arguments <- getArgs
    case arguments of
        "--tooling" : paths@(_ : _) -> mapM_ checkTooling paths
        "--flipped" : paths@(_ : _) -> mapM_ (check True True) paths
        "--no-underscores" : paths@(_ : _) -> mapM_ (check False False) paths
        [] -> die "supply at least one formula file"
        paths -> mapM_ (check False True) paths
  where
    check flipped underscores path = do
        input <- Bytes.readFile path
        case runParser (sourceFile (fixities flipped) underscores) path input of
            Left problem -> die (errorBundlePretty problem)
            Right entries -> mapM_ (putStrLn . describeEntry) entries
    checkTooling path = do
        input <- Bytes.readFile path
        let (reported, roots) = runWriter (runParserT (toolingFile (fixities False)) path input)
        case reported of
            Left bundle -> mapM_ (putStrLn . describeEntry . Recovered) (bundleErrors bundle)
            Right () -> pure ()
        mapM_ print roots
