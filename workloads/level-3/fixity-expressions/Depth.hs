{-# OPTIONS_GHC -fno-full-laziness -fno-cse #-}
module Depth (main) where

import Control.Exception (evaluate)
import Control.Monad (replicateM_, unless)
import qualified Data.ByteString.Char8 as B
import Data.Functor.Identity (Identity)
import GHC.Clock (getMonotonicTimeNSec)
import GHC.Stats (allocated_bytes, getRTSStats)
import qualified Main as Cost
import Main (Entry(..), Declaration(..), Expr(..), Span(..))
import System.Environment (getArgs)
import System.Mem (performGC)
import Text.Megaparsec (errorOffset, runParser)

-- Force every published constructor and span. The deep cases have a
-- single spine. No recursive Eq or Show on a partially lazy tree.
leaf :: Int -> Expr -> Bool
leaf i (Name (Span a b) name) = a == i && b == i + 1 && B.length name == 1
leaf _ _ = False

siblings :: Int -> Int -> [Expr] -> Bool
siblings i hi [] = i == hi
siblings i hi (x : xs) = leaf i x && siblings (i + 2) hi xs

spine :: Char -> Int -> Int -> Expr -> Bool
spine 'm' 9 24 (Binary (Span 9 24) '+' (Binary (Span 9 18) '+' calls a) powers) =
    spine 'c' 9 16 calls && leaf 17 a && spine 'p' 19 24 powers
spine _ lo hi x | hi == lo + 1 = leaf lo x
spine 'g' lo hi (Group (Span a b) child) =
    a == lo && b == hi && spine 'g' (lo + 1) (hi - 1) child
spine shape lo hi (Call (Span a b) (Span c d) name args) =
    a == lo && b == hi && c == lo && d == lo + 1 && B.length name == 1 &&
    case (shape, args) of
        ('c', [child]) -> spine 'c' (lo + 2) (hi - 1) child
        ('a', xs) -> siblings (lo + 2) hi xs
        _ -> False
spine 'l' lo hi (Binary (Span a b) '+' x y) =
    a == lo && b == hi && leaf (hi - 1) y && spine 'l' lo (hi - 2) x
spine 'p' lo hi (Binary (Span a b) '^' x y) =
    a == lo && b == hi && leaf lo x && spine 'p' (lo + 2) hi y
spine _ _ _ _ = False

-- Retain the same compiled parser across runs and call it afresh.
{-# NOINLINE check #-}
check :: Cost.Parser Identity [Entry] -> B.ByteString -> Bool
check grammar input =
    case (shape, runParser grammar "depth.cost" input) of
        ('r', Right [Recovered err, Accepted row]) ->
            errorOffset err == size - 12 && valid (size - 11) row
        (_, Right [Accepted row]) -> shape /= 'r' && valid 0 row
        _ -> False
  where
    size = B.length input
    shape = B.index input 5
    valid first (Cost (Span a b) name expr) =
        a == first && b == size - 1 && B.length name == 1 && spine shape (first + 9) b expr

main :: IO ()
main = do
    [count] <- getArgs
    input <- B.readFile "depth.cost"
    grammar <- evaluate (Cost.sourceFile (Cost.fixities False) True)
    performGC
    before <- allocated_bytes <$> getRTSStats
    start <- getMonotonicTimeNSec
    replicateM_ (read count) $ do
        ok <- evaluate (check grammar input)
        unless ok (fail "unexpected depth result")
    end <- getMonotonicTimeNSec
    performGC
    after <- allocated_bytes <$> getRTSStats
    putStrLn (count ++ "," ++ show (end - start) ++ "," ++ show (after - before))
