module Main (main) where

import Control.Applicative ((<|>))
import qualified Data.List.NonEmpty as NE
import qualified Data.Set as Set
import Data.Void (Void)
import Text.Megaparsec
    ( ErrorItem(Tokens), ParseError(TrivialError), Parsec
    , getOffset, observing, parse, try )
import Text.Megaparsec.Char (char, string)

type Parser = Parsec Void String

check :: Parser Char -> IO ()
check rule = case parse ((,) <$> observing rule <*> getOffset) "group" "ab" of
    Right (Left (TrivialError at _ expected), cursor)
        | [Tokens chars] <- Set.toList expected -> print (cursor, at, NE.toList chars)
    other -> error (show other)

main :: IO ()
main = do
    let p = try (string "ab" *> char '!')
        q = char 'm'
        r = char 'a' *> char 'r'
    check (p <|> q <|> r)
    check ((p <|> q) <|> r)
    check (p <|> (q <|> r))
