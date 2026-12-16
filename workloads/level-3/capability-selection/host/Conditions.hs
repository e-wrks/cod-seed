-- Separate interpreter for one already aligned implementation head.
-- Each field represents the selected witness of one canonical application.
module Main where

import Data.List (permutations)
import qualified Data.Set as S
import Control.Monad (forM_, unless)

newtype Scan = Scan Int
newtype Manifest = Manifest Int
type Route = Scan -> Manifest -> Int
type E = Scan -> Manifest -> Bool
type C = Scan -> Manifest -> Ordering
type D = Manifest -> Scan -> Ordering
data Key = E | C | D deriving (Eq, Ord)
data Proof t = Absent | Broken | Have t
data World = World (Proof E) (Proof C) (Proof D)
data Demand t = Demand (S.Set Key) (World -> Proof t)
data Problem = Missing | Invalid | Tied deriving (Show, Eq)

instance Functor Proof where
    fmap f (Have x) = Have (f x)
    fmap _ Absent = Absent
    fmap _ Broken = Broken
instance Applicative Proof where
    pure = Have
    Broken <*> _ = Broken
    _ <*> Broken = Broken
    Absent <*> _ = Absent
    _ <*> Absent = Absent
    Have f <*> Have x = Have (f x)
instance Functor Demand where
    fmap f (Demand keys get) = Demand keys (fmap f . get)
instance Applicative Demand where
    pure x = Demand S.empty (const (Have x))
    Demand a f <*> Demand b x = Demand (a <> b) (\w -> f w <*> x w)

eq :: Demand E
eq = Demand (S.singleton E) (\(World e _ _) -> e)
cmp :: Demand C
cmp = Demand (S.singleton C) (\(World _ c _) -> c)
rev :: Demand D
rev = Demand (S.singleton D) (\(World _ _ d) -> d)

data Policy = Eligible | Count | Inclusion
resolve :: Policy -> World -> [Demand Route] -> Either Problem Route
resolve policy world rules =
    let allProofs = [(k, get world) | Demand k get <- rules]
        valid = [(k, f) | (k, Have f) <- allProofs]
        invalid (_, Broken) = True
        invalid _ = False
        dominates x y = case policy of
            Eligible -> True
            Count -> S.size x >= S.size y
            Inclusion -> y `S.isSubsetOf` x
        best = [f | (k, f) <- valid, all (dominates k . fst) valid]
    in if any invalid allProofs then Left Invalid else case (valid, best) of
        ([], _) -> Left Missing
        (_, [f]) -> Right f
        _ -> Left Tied

main :: IO ()
main = do
    let e = (\same x y -> if same x y then 10 else 1) <$> eq
        c = (\order x y -> if order x y == LT then 2 else 20) <$> cmp
        ec = (\same order x y -> if same x y then 30 else
                  if order x y == LT then 3 else 31) <$> eq <*> cmp
        cd = (\order reverseOrder x y ->
                 if order x y == LT && reverseOrder y x == GT then 5 else 50) <$> cmp <*> rev
        world = World (Have (\(Scan a) (Manifest b) -> a == b))
                      (Have (\(Scan a) (Manifest b) -> compare a b))
                      (Have (\(Manifest b) (Scan a) -> compare b a))
        World first _ _ = world
        only = World first Absent Absent
        check policy w family want = forM_ (permutations family) $ \decls -> do
            let got = (\f -> f (Scan 16) (Manifest 17)) <$> resolve policy w decls
            unless (got == want) (error (show (got,want)))
    check Inclusion only [c] (Left Missing)
    check Inclusion only [e,ec] (Right 1)
    check Inclusion world [e,ec] (Right 3)
    check Inclusion world [c,e,ec] (Right 3)
    check Inclusion world [e,c] (Left Tied)
    check Inclusion world [e,cd] (Left Tied)
    check Inclusion world [e,e] (Left Tied)
    check Inclusion world [pure (\_ _ -> 9),e] (Right 1)
    check Inclusion (World first Broken Absent) [e,ec] (Left Invalid)
    check Eligible world [e,ec] (Left Tied)
    check Count world [e,cd] (Right 5)
    putStrLn "Conditional proof model: EC 3, E/C and E/CD tied, counting gives 5"
