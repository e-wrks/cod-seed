{-# LANGUAGE CPP, FlexibleContexts #-}
module Main where

import Family
import Factory
import Twice
import Prelude hiding (Monad, (>>=), pure)
import Pcl (event, newLeaf, Other(..))
import qualified Text.Megaparsec as M
import Text.Megaparsec.Char (char, string)
import qualified Data.List.NonEmpty as NE
import qualified Data.Set as Set
import Control.Exception (IOException, finally, try)
import Control.Monad (unless)
import Control.Monad.State.Strict (runStateT, liftIO)
import Data.IORef

expect :: (Eq t, Show t) => t -> t -> IO ()
expect wanted got = unless (wanted == got) (error (show (wanted,got)))

run :: Run t -> IO (Either (Int,String) t, Int, [Int])
run job = do
    (result, events) <- runStateT (M.runParserT ((,) <$> M.observing job <*> M.getOffset) "" "ab") []
    case result of
        Right (Right v,c) -> return (Right v,c,events)
        Right (Left (M.TrivialError n _ es),c) ->
            return (Left (n,concat [NE.toList t | M.Tokens t <- Set.toAscList es]),c,events)
        _ -> error "unexpected result"

test :: (Show a, Eq a) => Action k Run a -> Either (Int,String) a -> Int -> [Int] -> IO ()
test x result pos trace = do
    actual <- run (invoke x)
    expect (result,pos,trace) actual

keep :: Monad f => f a -> (a -> f a) -> f a
keep x unit = twice x unit unit
viaInt :: Monad (Action k Run) => Action k Run Bool -> Action k Run Bool
viaInt x = twice x (pure . fromEnum) (pure . (/= (0::Int)))

client :: Bool -> IO ()
client pick = do
    let first = wrapped pick
        fallback = parse (event 30 >> return True)
        wanted = Right pick
        trace = [if pick then 20 else 10]
        packed = hidden pick
        seven = parse (event 30 >> return (7::Int))
    test (first <|> fallback) wanted 0 trace
    test (packed <|> fallback) wanted 0 trace
    test (relay (present packed) fallback) wanted 0 trace
    test (choose first fallback) wanted 0 trace
    test (twice (present packed) pure pure <|> fallback) wanted 0 trace
    let number = select (present packed) (pure . fromEnum)
    test (number <|> seven) (Right (fromEnum pick)) 0 trace
    test (seven <|> number) (Right 7) 0 [30]
    test (observation (forget first)) wanted 0 trace

main :: IO ()
main = do
    mapM_ client [False,True,False]
    slot <- newIORef (hidden False)
    old <- readIORef slot
    let retained = old <|> hidden True
    writeIORef slot (hidden True)
    fresh <- readIORef slot
    test retained (Right False) 0 [10]
    test (fresh <|> old) (Right True) 0 [20]
    let leaf f n x = f (event n >> return x)
        b = leaf predicate 20 False
        c = leaf predicate 30 True
        gates = flag <|> b
        a = wrapped False
        second = leaf parse 20 False
        third = leaf parse 30 True
        tokens = a <|> second
    test (twice gates pure pure <|> c) (Right True) 0 [10,20,30]
    test (twice tokens pure pure <|> third) (Right False) 0 [10]
    test (viaInt gates <|> c) (Right True) 0 [10,20,30]
    test (viaInt tokens <|> third) (Right False) 0 [10]
    test (gates <|> (b <|> c)) (Right True) 0 [10,20,20,30]
    test (tokens <|> (second <|> third)) (Right False) 0 [10]
    test (keep (gates <|> b) pure <|> c) (Right True) 0 [10,20,20,30]
    test (keep (tokens <|> second) pure <|> third) (Right False) 0 [10]
    let raw = event 10 >> return False
    test (predicate raw <|> c) (Right True) 0 [10,30]
    test (parse raw <|> third) (Right False) 0 [10]
    test (legacy raw <|> legacy raw <|> c) (Right True) 0 [10,10,30]
    test (predicate (invoke (forget a)) <|> c) (Right True) 0 [10,30]
    let delayed = select (ordinary (7::Int) :: Action Ordinary Run Int)
                         (\v -> pure (forget (leaf parse 42 v)))
    (_,pos,seen) <- run (invoke delayed)
    expect (0,[]) (pos,seen)
    test (join delayed) (Right 7) 0 [42]
    putStrLn "gate 10,20,30 and 10,20,20,30. Parser false 10. Both via Int. Hidden 0@10 and 7@30."
    let one = parse (event 10 >> char 'a')
        step _ = parse (event 20 >> char 'r')
        right = parse (event 30 >> char 'a')
        left = twice one step pure
    test (left <|> right) (Left (1,"r")) 1 [10,20]
    test (attempt left <|> right) (Right 'a') 1 [10,20,30]
    let p = attempt (parse (event 1 >> string "ab" >> char '!'))
        q = parse (event 2 >> char 'm')
        r = parse (event 3 >> char 'a' >> char 'r')
        pq = p <|> q
        qr = q <|> r
    mapM_ (\job -> test job (Left (1,"r")) 1 [1,2,3])
          [p <|> q <|> r, pq <|> r, twice pq pure pure <|> r]
    mapM_ (\job -> test job (Left (2,"!")) 1 [1,2,3])
          [p <|> (q <|> r), p <|> qr, p <|> twice qr pure pure]
    mapM_ (\job -> test job (Left (1,"r")) 1 [1,2,2,3])
          [(p <|> q) <|> (q <|> r), relay pq qr, choose pq qr]
    test (q <|> q) (Left (0,"m")) 0 [2,2]
    test (twice (q <|> pure 'x') (const (parse (char 'z'))) pure) (Left (0,"mz")) 0 [2]
    test (q <|> parse (liftIO (client True) >> event 42 >> return 'x')) (Right 'x') 0 [2,42]
    test (fromRule (newLeaf (event 70 >> return False)) <|> third) (Right False) 0 [70]
    test (fromRule (Other (event 10 >> return False)) <|> third) (Right False) 0
#ifdef BRIDGE
        [80,10]
#else
        [10]
#endif
    clean <- newIORef (0::Int)
    let failIO = liftIO (ioError (userError "left") `finally` modifyIORef' clean (+1))
        abort = twice one (const (parse failIO)) pure
    result <- try (run (invoke (attempt abort <|> right))) :: IO (Either IOException (Either (Int,String) Char,Int,[Int]))
    case result of
        Left _ -> do n <- readIORef clean; expect 1 n
        Right _ -> error "exception retried"
    putStrLn "committed r@1 and retry a@1. Groups r@1 !@2 r@1. Hints mz. Nested run and cleanup."
