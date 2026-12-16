{-# LANGUAGE CPP, FlexibleContexts #-}
module Main where

import Pcl
import Broad (broad)
import Producer (rule, opaque)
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

observeRun :: Run t -> IO (Either (Int,String) t, Int, [Int])
observeRun x = do
    (result, events) <- runStateT (M.runParserT ((,) <$> M.observing x <*> M.getOffset) "" "ab") []
    case result of
        Right (Right v,c) -> pure (Right v,c,events)
        Right (Left (M.TrivialError n _ es),c) ->
            pure (Left (n,concat [NE.toList t | M.Tokens t <- Set.toAscList es]),c,events)
        _ -> error "unexpected result"

p, q, r :: Leaf Char
p = Leaf (event 1 >> M.try (string "ab" >> char '!'))
q = Leaf (event 2 >> char 'm')
r = Leaf (event 3 >> char 'a' >> char 'r')

-- This relay only knows the public operation.
combine :: Alternative l r Run t => l -> r -> Choice l r Run t
combine a b = a <|> b

main :: IO ()
main = do
    let left = p <|> q
        right = q <|> r
        check x pos tok visits = observeRun x >>= expect (Left (pos,tok),1,visits)
    check (observe (p <|> q <|> r)) 1 "r" [1,2,3]
    check (observe (p <|> (q <|> r))) 2 "!" [1,2,3]
    check (observe ((p <|> q) <|> (q <|> r))) 1 "r" [1,2,2,3]
    check (observe (left <|> r)) 1 "r" [1,2,3]
    check (observe (p <|> right)) 2 "!" [1,2,3]
    check (observe (left <|> right)) 1 "r" [1,2,2,3]
    check (observe (combine left right)) 1 "r" [1,2,2,3]
    check (observe (choose left right)) 1 "r" [1,2,2,3]
    check (observe (r <|> p)) 1 "r" [3]
    observeRun (observe (q <|> q)) >>= expect (Left (0,"m"),0,[2,2])
    observeRun (observe (q <|> Leaf (pure 'x')) >> char 'z') >>= expect (Left (0,"mz"),0,[2])
    observeRun (observe (Leaf (char 'a') <|> p)) >>= expect (Right 'a',1,[])
    let yes = event 20 >> pure True
        no = event 10 >> pure False
    observeRun (invoke (Predicate no <|> Predicate yes)) >>= expect (Right True,0,[10,20])
    mapM_ (client yes) [False,True,False]
    let reenter = liftIO (client yes True) >> event 42 >> pure 'x'
    observeRun (observe (q <|> Leaf reenter)) >>= expect (Right 'x',0,[2,42])
    visits <- newIORef (0::Int)
    let raises = liftIO (ioError (userError "stopped") `finally` modifyIORef' visits (+1))
    broken <- try (observeRun (observe (Leaf raises <|> q))) :: IO (Either IOException (Either (Int,String) Char,Int,[Int]))
    case broken of
        Left _ -> readIORef visits >>= expect 1
        _ -> error "exception retried"
    putStrLn "left r@1, right !@2, pairs r@1, cursor 1. Predicate 10 20, accepted false 10."
    let x = Leaf (event 10 >> pure False)
        y = Leaf (event 20 >> pure True)
        wrong action = observeRun action >>= expect (Right True,0,[10,20])
    wrong (broad x y)
    wrong (broad (erase x) y)
    wrong (broad x (Predicate (invoke y)))
    putStrLn "Bool fallback retries all three, including accepted false"

client :: Run Bool -> Bool -> IO ()
client yes second = do
    let x = rule second
        right = newLeaf yes
        pair :: Packed Bool
        pair = pack (combine x right)
        both = pair <|> pair
        mapped = mapRule (\v -> if v then 9 else 0 :: Int) both
        more = newLeaf (event 30 >> pure (7::Int))
#ifdef BRIDGE
        visits = if second then [80,10] else [10]
#else
        visits = [10]
#endif
    observeRun (invoke (opaque second)) >>= expect (Right False,0,visits)
    observeRun (observe (x <|> right)) >>= expect (Right False,0,visits)
    observeRun (observe both) >>= expect (Right False,0,visits)
    observeRun (observe (mapped <|> more)) >>= expect (Right 0,0,visits)
    observeRun (observe (more <|> mapped)) >>= expect (Right 7,0,[30])
    let pair2 = relay mapped more
    observeRun (observe (pair2 <|> pair2)) >>= expect (Right 0,0,visits)
