{- cabal:
build-depends: base, bytestring, text, containers, megaparsec == 9.8.3, parser-combinators == 1.3.0
-}
module Main (main) where

import Control.Applicative (many, some, (<|>))
import Control.Monad (void)
import Control.Monad.Combinators.Expr (Operator (..), makeExprParser)
import Data.ByteString.Char8 (ByteString)
import qualified Data.ByteString.Char8 as Bytes
import Data.Function (on)
import Data.List (find, groupBy, sortOn)
import qualified Data.List.NonEmpty as NonEmpty
import Data.Ord (Down (..))
import qualified Data.Set as Set
import qualified Data.Text as Text
import qualified Data.Text.Encoding as Utf8
import Data.Void (Void)
import Data.Word (Word8, Word64)
import System.Environment (getArgs)
import System.Exit (die)
import Text.Megaparsec
    ( ErrorItem (..), ParseError (..), Parsec, eof, errorBundlePretty, failure, getInput, getOffset
    , label, notFollowedBy, runParser, satisfy, single, takeP, takeWhileP, withRecovery
    )
import Text.Read (readMaybe)

type Parser = Parsec Void ByteString
data Span = Span Int Int deriving (Show)
data Token = Token Span ByteString deriving (Show)
data Expr = Number Span Integer | Group Span Expr | Binary Span Token Expr Expr deriving (Show)
data Entry = Accepted Expr | Recovered (ParseError ByteString Void)

data Associativity = Leftward | Rightward | Neither
data Operation = Decimal | Multiply
data Fixity = Fixity ByteString Word64 Associativity Operation

spelling :: Fixity -> ByteString
spelling (Fixity symbol _ _ _) = symbol

rank :: Fixity -> Word64
rank (Fixity _ precedence _ _) = precedence

parseVocabulary :: ByteString -> Either String [Fixity]
parseVocabulary input = do
    entries <- traverse row (Bytes.lines input)
    if Set.size (Set.fromList (map spelling entries)) == length entries
        then Right entries
        else Left "duplicate operator spelling"
  where
    row line = case Bytes.words line of
        [direction, precedence, meaning, symbol]
            | Just associativity <- lookup (Bytes.unpack direction) directions
            , Just priority <- readMaybe (Bytes.unpack precedence)
            , Just operation <- lookup (Bytes.unpack meaning) operations
            , not (Bytes.null symbol) && operatorChunk symbol == symbol
            , symbol /= Bytes.pack "//" && symbol /= Bytes.pack "::" ->
                Right (Fixity symbol priority associativity operation)
        _ -> Left ("invalid vocabulary row " ++ show line)
    directions = [("left", Leftward), ("right", Rightward), ("none", Neither)]
    operations = [("decimal", Decimal), ("multiply", Multiply)]

asChar :: Word8 -> Char
asChar = toEnum . fromIntegral

byte :: Char -> Parser Word8
byte = single . fromIntegral . fromEnum

spanned :: Parser a -> Parser (Span, a)
spanned parser = do
    first <- getOffset
    value <- parser
    past <- getOffset
    pure (Span first past, value)

lexeme :: Parser a -> Parser a
lexeme parser = parser <* horizontalSpace

horizontalSpace :: Parser ()
horizontalSpace = void (takeWhileP Nothing (\byteValue -> byteValue == 32 || byteValue == 9))

operatorChar :: Char -> Bool
operatorChar char = char `elem` ("!$%&*+-./:<=>|" :: String)

operatorChunk :: ByteString -> ByteString
operatorChunk input = Bytes.take (Bytes.length input - Bytes.length (remaining input)) input
  where
    middleDot = Utf8.encodeUtf8 (Text.singleton '·')
    remaining bytes = case Bytes.dropWhile operatorChar bytes of
        rest | Just more <- Bytes.stripPrefix middleDot rest -> remaining more
             | otherwise -> rest

tokenItem :: ByteString -> Maybe (ErrorItem Word8)
tokenItem = fmap Tokens . NonEmpty.nonEmpty . map (fromIntegral . fromEnum) . Bytes.unpack

symbolToken :: ByteString -> Parser Token
symbolToken wanted = do
    input <- getInput
    let actual = operatorChunk input
        seen = if Bytes.null input then Just EndOfInput
            else tokenItem (if Bytes.null actual then Bytes.take 1 input else actual)
    if actual == wanted
        then uncurry Token <$> lexeme (spanned (takeP Nothing (Bytes.length actual)))
        else failure seen (Set.fromList (maybe [] pure (tokenItem wanted)))

exprSpan :: Expr -> Span
exprSpan (Number range _) = range
exprSpan (Group range _) = range
exprSpan (Binary range _ _ _) = range

binary :: Token -> Expr -> Expr -> Expr
binary operator left right = Binary (Span first past) operator left right
  where
    Span first _ = exprSpan left
    Span _ past = exprSpan right

operatorTable :: [Fixity] -> [[Operator Parser Expr]]
operatorTable = map (map describe) . groupBy ((==) `on` rank) . sortOn (Down . rank)
  where
    describe (Fixity symbol _ associativity _) =
        let parse = binary <$> symbolToken symbol
         in case associativity of
                Leftward -> InfixL parse
                Rightward -> InfixR parse
                Neither -> InfixN parse

expression :: [Fixity] -> Parser Expr
expression vocabulary = expr
  where
    expr = makeExprParser term (operatorTable vocabulary)
    term = label "term" (grouped <|> number)
    number = uncurry Number <$> lexeme (spanned boundedDecimal)
    boundedDecimal = do
        value <- read <$> some (asChar <$> satisfy isDigitByte)
        if value <= toInteger (maxBound :: Word64)
            then pure value
            else fail "decimal literal exceeds 18446744073709551615"
    grouped = uncurry Group <$> lexeme
        (spanned (lexeme (byte '(') *> expr <* expressionEnd ('c' NonEmpty.:| "losing parenthesis") (void (byte ')'))))
    isDigitByte value = value >= 48 && value <= 57

expressionEnd :: NonEmpty.NonEmpty Char -> Parser () -> Parser ()
expressionEnd description terminator = do
    input <- getInput
    let actual = operatorChunk input
    if Bytes.null actual
        then label (NonEmpty.toList description) terminator
        else failure (tokenItem actual) (Set.singleton (Label description))

lineEnd :: Parser ()
lineEnd = expressionEnd ('e' NonEmpty.:| "nd of formula") (void (byte '\n') <|> eof)

sourceFile :: [Fixity] -> Parser [Entry]
sourceFile vocabulary = many (notFollowedBy eof *> withRecovery recover formula) <* eof
  where
    formula = horizontalSpace *> (Accepted <$> expression vocabulary) <* lineEnd
    recover problem = Recovered problem <$ takeWhileP Nothing (/= 10) <* lineEnd

evaluate :: [Fixity] -> Expr -> Maybe Integer
evaluate _ (Number _ value) = Just value
evaluate vocabulary (Group _ child) = evaluate vocabulary child
evaluate vocabulary (Binary _ (Token _ symbol) left right) = do
    Fixity _ _ _ operation <- find ((== symbol) . spelling) vocabulary
    a <- evaluate vocabulary left
    b <- evaluate vocabulary right
    pure $ case operation of
        Decimal -> 10 * a + b
        Multiply -> a * b

describeEntry :: [Fixity] -> Entry -> String
describeEntry vocabulary (Accepted value) = show (evaluate vocabulary value) ++ " " ++ show value
describeEntry _ (Recovered (TrivialError offset unexpected expected)) =
    unwords ["invalid", show offset, describeUnexpected offset unexpected, show (Set.toAscList expected)]
describeEntry _ (Recovered (FancyError offset issues)) =
    unwords ["invalid", show offset, show (Set.toAscList issues)]

describeUnexpected :: Int -> Maybe (ErrorItem Word8) -> String
describeUnexpected first (Just (Tokens values)) =
    show (Token (Span first (first + length values)) (Bytes.pack (map asChar (NonEmpty.toList values))))
describeUnexpected _ item = show item

main :: IO ()
main = do
    arguments <- getArgs
    case arguments of
        [vocabularyPath, formulasPath] -> do
            vocabulary <- Bytes.readFile vocabularyPath >>= either die pure . parseVocabulary
            input <- Bytes.readFile formulasPath
            case runParser (sourceFile vocabulary) formulasPath input of
                Left problem -> die (errorBundlePretty problem)
                Right entries -> mapM_ (putStrLn . describeEntry vocabulary) entries
        _ -> die "supply the vocabulary file and formula file"
