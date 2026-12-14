module Main (main) where

import Control.Applicative ((<|>))
import qualified Data.ByteString.Char8 as C
import Data.List.NonEmpty (NonEmpty(..))
import qualified Data.Set as Set
import Data.Void (Void)
import Reference (Parser, byte, limitedDecimal)
import System.Exit (die)
import Text.Megaparsec (ErrorFancy(..), ErrorItem(..), ParseError(..), eof, getOffset, observing, runParser, try)

check :: Parser Int -> String -> Either (ParseError C.ByteString Void) Int -> IO ()
check parser text expected =
    case runParser ((,) <$> observing parser <*> getOffset) "" (C.pack text) of
        Right (result, past) | result == expected -> print past
        other -> die (show other)

main :: IO ()
main = do
    let small = limitedDecimal 3 "count" "small"
        larger = limitedDecimal 4 "count" "large" <* eof
        alternative = try small <|> larger
        prefixed = byte '[' *> larger
        miss i c = Left . TrivialError i (Just (Tokens (fromIntegral (fromEnum c) :| []))) . Set.fromList
        open = Tokens (91 :| [])
        count = Label ('c' :| "ount")
    check larger "4" (Right 4)
    check alternative "4" (Right 4)
    check alternative "3" (Right 3)
    check prefixed "[4" (Right 4)
    check prefixed "4" (miss 0 '4' [open])
    check (byte '@' *> prefixed) "@4" (miss 1 '4' [open])
    check prefixed "[x" (miss 1 'x' [count])
    check alternative "x" (miss 0 'x' [count])
    check alternative "4x" (Left (FancyError 1 (Set.singleton (ErrorFail "small"))))
    -- The original Megaparsec lexeme retains a digit hint. The CoD policy
    -- from the alternative experiment explicitly disables it.
    check larger "4x" (miss 1 'x' [count, EndOfInput])
