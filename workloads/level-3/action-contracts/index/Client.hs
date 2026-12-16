{-# LANGUAGE TypeFamilies #-}
module Main where

import Prelude hiding (Monad, (>>=), pure)
import Contracts
import Twice
import Producer
import qualified Text.Megaparsec as M
import Text.Megaparsec.Char (char,string)
import Control.Monad.Trans.State.Strict (runState)
import qualified Data.List.NonEmpty as NE
import qualified Data.Set as S

observe :: Job m a -> (Either (Int,String) a,Int,[(Int,Int)])
observe x = case runState (M.runParserT ((,) <$> M.observing (invoke x) <*> M.getOffset) "" "ab") [] of
    (Right (Right a,n),xs) -> (Right a,n,xs)
    (Right (Left (M.TrivialError pos _ items),n),xs) ->
        (Left (pos,concat [NE.toList t | M.Tokens t <- S.toAscList items]),n,xs)
    _ -> error "unexpected outcome"

check :: (Eq a,Show a) => Job m a -> Either (Int,String) a -> Int -> [(Int,Int)] -> IO ()
check x result cursor visits =
    let actual = observe x in
    if actual == (result,cursor,visits) then print actual else error (show actual)

viaInt :: Monad m => Job m Bool -> Job m Bool
viaInt x = twice x (liftStep fromEnum) (liftStep (/= (0::Int)))

-- Both operations are prerequisites of Parser. The indexed result
-- restriction still needs its own proof on the generic path.
recover :: (Parser m, Admits m a) => Job m a -> Job m a -> Job m a
recover x y = attempt (twice x pure pure) <|> y

main :: IO ()
main = do
    let p = predicate (event 10 >> return False)
        q = predicate (event 20 >> return False)
        r = predicate (event 30 >> return True)
        a = supply False
        b = parsed (event 20 >> return False)
        c = parsed (event 30 >> return True)
        g = p <|> q
        t = a <|> b
        seven = parsed (event 30 >> return (7::Int))
        zero = t >>= liftStep fromEnum
    check (twice g pure pure <|> r) (Right True) 0 [(10,0),(20,0),(30,0)]
    check (viaInt g <|> r) (Right True) 0 [(10,0),(20,0),(30,0)]
    check (g <|> (q <|> r)) (Right True) 0 [(10,0),(20,0),(20,0),(30,0)]
    mapM_ (\job -> check job (Right False) 0 [(10,0)])
        [twice t pure pure <|> c, viaInt t <|> c, t <|> (b <|> c)]
    check (zero <|> seven) (Right 0) 0 [(10,0)]
    check (seven <|> zero) (Right 7) 0 [(30,0)]
    check (supply True <|> t) (Right True) 0 [(20,0)]
    let delayed = t >>= liftStep (const seven)
    case observe delayed of
        (Right _,0,[(10,0)]) -> check (join delayed) (Right 7) 0 [(10,0),(30,0)]
        _ -> error "early invocation"
    let x = parsed (event 10 >> char 'a')
        k = Action (const (event 20 >> char 'r'))
        lhs = twice x k pure
        rhs = parsed (event 30 >> char 'a')
    check (lhs <|> rhs) (Left (1,"r")) 1 [(10,0),(20,1)]
    check (recover lhs rhs) (Right 'a') 1 [(10,0),(20,1),(30,0)]
    let l = attempt (parsed (event 1 >> string "ab" >> char '!'))
        m = parsed (event 2 >> char 'm')
        n = parsed (event 3 >> char 'a' >> char 'r')
    check (l <|> m <|> n) (Left (1,"r")) 1 [(1,0),(2,0),(3,0)]
    check (l <|> (m <|> n)) (Left (2,"!")) 1 [(1,0),(2,0),(3,0)]
    check ((l <|> m) <|> (m <|> n)) (Left (1,"r")) 1 [(1,0),(2,0),(2,0),(3,0)]
    check ((m <|> parsed (return 'x')) >>= Action (const (char 'z'))) (Left (0,"mz")) 0 [(2,0)]
