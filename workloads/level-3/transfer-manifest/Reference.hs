{- cabal:
build-depends: base, bytestring, containers, megaparsec == 9.8.3
-}
module Main (main) where

import Control.Applicative (many, (<|>))
import Control.Monad (void)
import Data.ByteString.Char8 (ByteString)
import qualified Data.ByteString.Char8 as Bytes
import qualified Data.List.NonEmpty as NonEmpty
import qualified Data.Set as Set
import Data.Void (Void)
import Data.Word (Word8)
import System.Environment (getArgs)
import System.Exit (die)
import Text.Megaparsec
    ( ErrorItem (..), ParseError (..), Parsec, State (..), bundleErrors, count, eof, errorBundlePretty
    , errorOffset, getOffset, getParserState, label, lookAhead, notFollowedBy, observing
    , registerParseError, runParser, satisfy, setParserState, single, takeWhile1P, takeWhileP, try, withRecovery
    )
import Text.Megaparsec.Byte (string)

type Parser = Parsec Void ByteString

data Span = Span Int Int deriving (Show)

data Declaration
    = InlineFrame Span (Span, ByteString) (Span, ByteString)
    | FrameReference Span (Span, ByteString) (Span, ByteString)
    | Route Span (Span, ByteString) (Span, ByteString)
    deriving (Show)

data Entry = Accepted Declaration | Recovered (ParseError ByteString Void)

spanned :: Parser a -> Parser (Span, a)
spanned p = do
    first <- getOffset
    value <- p
    past <- getOffset
    pure (Span first past, value)

horizontalSpace :: Parser ()
horizontalSpace = void (takeWhileP Nothing (ascii (\c -> c == ' ' || c == '\t')))

ascii :: (Char -> Bool) -> Word8 -> Bool
ascii matches = matches . toEnum . fromIntegral

byte :: Char -> Parser Word8
byte = single . fromIntegral . fromEnum

lexeme :: Parser a -> Parser a
lexeme p = p <* horizontalSpace

symbol :: ByteString -> Parser ByteString
symbol = lexeme . string

lowercase, digit, identifierByte :: Char -> Bool
lowercase c = 'a' <= c && c <= 'z'
digit c = '0' <= c && c <= '9'
identifierByte c = lowercase c || digit c || c == '_'

identifier :: String -> Parser (Span, ByteString)
identifier name = lexeme $ spanned $ label name $ do
    initial <- satisfy (ascii lowercase)
    rest <- takeWhileP Nothing (ascii identifierByte)
    pure (Bytes.cons (toEnum (fromIntegral initial)) rest)

keyword :: ByteString -> Parser ()
keyword name = void $ lexeme $ try (string name <* notFollowedBy (satisfy (ascii identifierByte)))

frameName :: Parser (Span, ByteString)
frameName = keyword (Bytes.pack "frame") *> identifier "frame name"

payloadLength :: Parser Int
payloadLength = lexeme $ do
    digits <- takeWhile1P (Just "payload length") (ascii digit)
    let size = Bytes.foldl' (\n c -> min 65536 (10 * n + fromEnum c - fromEnum '0')) 0 digits
    if size <= 65535 then pure size else fail "payload length exceeds 65535 bytes"

inlineFrame :: Int -> Parser Declaration
inlineFrame first = do
    name <- try (frameName <* lexeme (byte '['))
    size <- payloadLength
    void (lexeme (label "closing payload bracket" (byte ']')))
    void (byte ':')
    payload <- spanned $ Bytes.pack . map (toEnum . fromIntegral) <$> count size (label "payload byte" (satisfy (ascii (/= '\n'))))
    past <- getOffset
    pure (InlineFrame (Span first past) name payload)

frameReference :: Int -> Parser Declaration
frameReference first = do
    name <- frameName
    void (lexeme (byte '='))
    target@(Span _ past, _) <- identifier "source frame"
    pure (FrameReference (Span first past) name target)

route :: Int -> Parser Declaration
route first = do
    keyword (Bytes.pack "route")
    name <- identifier "route name"
    void (symbol (Bytes.pack "->"))
    target@(Span _ past, _) <- identifier "destination frame"
    pure (Route (Span first past) name target)

lineEnd :: Parser ()
lineEnd = label "end of declaration" (void (byte '\n') <|> eof)

declaration :: Parser Entry
declaration = do
    horizontalSpace
    first <- getOffset
    syntax <- inlineFrame first <|> frameReference first <|> route first
    horizontalSpace
    Accepted syntax <$ lineEnd

recoverDeclaration :: ParseError ByteString Void -> Parser Entry
recoverDeclaration issue = Recovered issue <$ takeWhileP Nothing (ascii (/= '\n')) <* lineEnd

manifest :: (ParseError ByteString Void -> Parser Entry) -> Parser [Entry]
manifest recover = many (notFollowedBy eof *> withRecovery recover declaration) <* eof

registerAndRecover :: ParseError ByteString Void -> Parser Entry
registerAndRecover issue = registerParseError issue *> recoverDeclaration issue

-- Drain the reference report at this test boundary so both AST values
-- and registered errors can be inspected by the driver.
collectReport :: Parser a -> Parser (a, [ParseError ByteString Void])
collectReport parser = do
    value <- parser
    state <- getParserState
    setParserState state { stateParseErrors = [] }
    pure (value, reverse (stateParseErrors state))

nestedManifest :: ByteString
    -> Parser ((Int, [Int]), (Int, [Int]), [Entry], [Entry], [ParseError ByteString Void])
nestedManifest input = do
    prefix <- count 3 (withRecovery registerAndRecover declaration)
    before <- checkpoint
    (inner, innerErrors) <- case runParser (collectReport (manifest registerAndRecover)) "<inner>" input of
        Left failure -> fail (errorBundlePretty failure)
        Right result -> pure result
    after <- checkpoint
    suffix <- manifest registerAndRecover
    pure (before, after, prefix ++ suffix, inner, innerErrors)
  where
    checkpoint = do
        state <- getParserState
        pure (stateOffset state, map errorOffset (reverse (stateParseErrors state)))

previewAndReplay :: Parser (Int, Entry, Entry)
previewAndReplay = do
    preview <- lookAhead (declaration *> declaration)
    restored <- getOffset
    first <- declaration
    pure (restored, preview, first)

rewindAfterFailure :: Parser (Int, Entry, Entry)
rewindAfterFailure = do
    probe <- observing (try (declaration *> declaration *> label "end of manifest" eof))
    restored <- getOffset
    first <- declaration
    pure (restored, either Recovered (const first) probe, first)

recoverAfterRewind :: Parser (Int, Entry, Entry)
recoverAfterRewind = do
    recovered <- withRecovery recoverDeclaration $
        try (declaration *> declaration <* label "end of manifest" eof)
    resumed <- getOffset
    next <- declaration
    pure (resumed, recovered, next)

failedRecovery :: Parser Entry
failedRecovery = do
    result <- observing $ withRecovery (const (Accepted <$> (getOffset >>= route))) declaration
    pure (either Recovered id result)

recoveryDiagnostic :: Parser ((Entry, Maybe Entry), [Entry])
recoveryDiagnostic = do
    first <- withRecovery recover ((\entry -> (entry, Nothing)) <$> declaration)
    rest <- manifest registerAndRecover
    pure (first, rest)
  where
    recover problem = do
        cursor <- getOffset
        probe <- observing (route cursor)
        original <- registerAndRecover problem
        pure (original, Just (either Recovered Accepted probe))

choosePayloadLimit :: Bool -> Bool -> Bool -> Parser Integer
choosePayloadLimit batchFirst rewindRight sameLimit = try (bounded batchFirst) <|> right
  where
    second = bounded (if sameLimit then batchFirst else not batchFirst)
    right = if rewindRight then try second else second
    bounded batch = do
        digits <- takeWhile1P (Just "payload length") (ascii digit)
        let value = read (Bytes.unpack digits) :: Integer
            (maximumValue, message) = if batch
                then (65535, "batch payload exceeds 65535 bytes")
                else (1048576, "stream payload exceeds 1048576 bytes")
        if value <= maximumValue then pure value else fail message

recoverPayloadPolicies :: Bool -> Bool -> Bool -> Parser (Int, [Entry])
recoverPayloadPolicies batchFirst rewindRight sameLimit = do
    void (string (Bytes.pack "frame bulk ["))
    cursor <- withRecovery recover (choosePayloadLimit batchFirst rewindRight sameLimit *> getOffset)
    rest <- manifest registerAndRecover
    pure (cursor, rest)
  where
    recover issue = do
        cursor <- getOffset
        void (registerAndRecover issue)
        pure cursor

diagnosticItem :: ErrorItem Word8 -> String
diagnosticItem EndOfInput = "end of input"
diagnosticItem (Label name) = NonEmpty.toList name
diagnosticItem (Tokens values) = show (NonEmpty.toList values)

describeEntry :: Entry -> String
describeEntry (Accepted ast) = show ast
describeEntry (Recovered (TrivialError offset unexpected expected)) =
    unwords ["invalid", show offset, show (fmap diagnosticItem unexpected), show (Set.map diagnosticItem expected)]
describeEntry (Recovered (FancyError offset issues)) =
    unwords ["invalid", show offset, show (Set.toAscList issues)]

-- A successful fallback reveals an empty failure. A consumed failure
-- reaches observing, which lets us inspect the cursor and error separately.
probeContinuation :: String -> Parser () -> IO ()
probeContinuation name parser =
    case runParser probe name (Bytes.pack "12xy") of
        Left problem -> die (errorBundlePretty problem)
        Right (cursor, outcome) -> putStrLn (name ++ " at " ++ show cursor ++ " " ++ outcome)
  where
    probe = do
        result <- observing (("matched" <$ parser) <|> pure "fallback")
        cursor <- getOffset
        pure (cursor, either (describeEntry . Recovered) id result)

-- The declaration includes leading space. Only its empty failure lets
-- this outer alternative start from the beginning of the line.
probeIndentation :: Parser [String]
probeIndentation = do
    first <- probe
    void (takeWhileP Nothing (ascii (/= '\n'))) <* lineEnd
    second <- probe
    pure [first, second]
  where
    probe = do
        result <- observing (("declaration" <$ declaration) <|> ("fallback" <$ string (Bytes.pack "wrong")))
        cursor <- getOffset
        pure (show cursor ++ " " ++ either (describeEntry . Recovered) id result)

main :: IO ()
main = do
    arguments <- getArgs
    case arguments of
        ["--line-end", path] -> do
            input <- Bytes.readFile path
            case runParser (observing (declaration <* byte '!')) path input of
                Left problem -> die (errorBundlePretty problem)
                Right result -> putStrLn (describeEntry (either Recovered id result))
        ["--indentation", path] -> do
            input <- Bytes.readFile path
            case runParser probeIndentation path input of
                Left problem -> die (errorBundlePretty problem)
                Right observations -> mapM_ putStrLn observations
        ["--continuations"] -> do
            let close = void (byte ']')
            probeContinuation "length" (payloadLength *> try (byte 'x' *> close))
            probeContinuation "choice" ((pure () <|> void (byte '1')) *> void (byte '2'))
            probeContinuation "recovery" (withRecovery (const (pure ())) (payloadLength *> close) *> close)
        ["--bundle", path] -> compareBundle path
        ["--payload-policies", path] -> do
            input <- Bytes.readFile path
            mapM_ (comparePayloadPolicies path input)
                [(True, False, False), (False, False, False), (True, True, False), (False, True, False), (True, True, True)]
            case runParser (choosePayloadLimit True False False <* eof) "<stream length>" (Bytes.pack "65536") of
                Left problem -> die (errorBundlePretty problem)
                Right value -> putStrLn ("accepted length " ++ show value)
        ["--nested", path] -> do
            input <- Bytes.readFile path
            case runParser (collectReport (nestedManifest input)) path input of
                Left failure -> die (errorBundlePretty failure)
                Right ((before, after, outer, inner, innerErrors), outerErrors) -> do
                    putStrLn ("before inner " ++ show before)
                    putStrLn ("inner")
                    mapM_ (putStrLn . describeEntry) inner
                    putStrLn ("inner report " ++ show (map errorOffset innerErrors))
                    putStrLn ("after inner " ++ show after)
                    putStrLn ("outer")
                    mapM_ (putStrLn . describeEntry) outer
                    putStrLn ("outer report " ++ show (map errorOffset outerErrors))
        ["--lookahead", path] -> compareControl previewAndReplay path
        ["--backtrack", path] -> compareControl rewindAfterFailure path
        ["--recover-rewind", path] -> compareControl recoverAfterRewind path
        ["--recovery-diagnostic", path] -> do
            input <- Bytes.readFile path
            case runParser (collectReport recoveryDiagnostic) path input of
                Left problem -> die (errorBundlePretty problem)
                Right (((original, probe), rest), reported) -> do
                    mapM_ (putStrLn . ("probe " ++) . describeEntry) probe
                    putStrLn ("original " ++ describeEntry original)
                    putStrLn ("report " ++ show (map (describeEntry . Recovered) reported))
                    mapM_ (putStrLn . describeEntry) rest
        ["--failed-recovery", path] -> do
            input <- Bytes.readFile path
            case runParser failedRecovery path input of
                Left problem -> die (errorBundlePretty problem)
                Right entry -> putStrLn (describeEntry entry)
        [] -> die "supply at least one manifest path"
        paths -> mapM_ compareFile paths
  where
    compareFile path = do
        input <- Bytes.readFile path
        case runParser (manifest recoverDeclaration) path input of
            Left problem -> die (errorBundlePretty problem)
            Right entries -> mapM_ (putStrLn . describeEntry) entries

    compareBundle path = do
        input <- Bytes.readFile path
        case runParser (manifest registerAndRecover) path input of
            Left bundle -> do
                putStrLn "failed"
                mapM_ (putStrLn . describeEntry . Recovered) (bundleErrors bundle)
            Right _ -> putStrLn "clean"

    compareControl parser path = do
        input <- Bytes.readFile path
        case runParser parser path input of
            Left problem -> die (errorBundlePretty problem)
            Right (restored, preview, first) -> do
                putStrLn ("restored " ++ show restored)
                putStrLn (describeEntry preview)
                putStrLn (describeEntry first)

    comparePayloadPolicies path input (batchFirst, rewindRight, sameLimit) =
        case runParser (collectReport (recoverPayloadPolicies batchFirst rewindRight sameLimit)) path input of
            Left problem -> die (errorBundlePretty problem)
            Right ((cursor, rest), errors) -> do
                putStrLn ("failure cursor " ++ show cursor)
                mapM_ (putStrLn . describeEntry . Recovered) errors
                mapM_ (putStrLn . describeEntry) rest
