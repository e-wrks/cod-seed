module Main where

import Control.Monad (forM_, void)
import qualified Data.List.NonEmpty as NE
import Data.Void (Void)
import Text.Megaparsec
import Text.Megaparsec.Char

type Parser = Parsec Void String

expression :: Bool -> Parser ()
expression mixed = call <|> void name
  where
    name = some lowerChar <* hspace
    punctuation c = char c <* hspace
    call = do
        n <- try (name <* punctuation '(')
        let list = if mixed && n /= "strict" then sepEndBy else sepBy
        void (list (expression mixed) (punctuation ','))
        void (punctuation ')')

main :: IO ()
main = do
    rows <- lines <$> getContents
    forM_ rows $ \source -> forM_ [False, True] $ \mixed ->
        case parse (expression mixed *> eof *> getOffset) "expression" source of
            Left errors -> putStrLn "0" >> print (errorOffset (NE.head (bundleErrors errors)))
            Right end -> putStrLn "1" >> print end
