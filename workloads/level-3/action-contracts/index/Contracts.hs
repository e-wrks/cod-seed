{-# LANGUAGE RoleAnnotations, TypeFamilies, ConstraintKinds #-}
module Contracts where

import Prelude hiding (Monad, (>>=), pure)
import Data.Kind (Constraint)
import Control.Monad.Trans.State.Strict (State, modify')
import Control.Monad.Trans.Class (lift)
import Data.Void (Void)
import Text.Megaparsec (ParsecT, getOffset)

type Run = ParsecT Void String (State [(Int,Int)])
type role Action nominal nominal nominal
newtype Action m i a = Action { call :: i -> Run a }
type Job m a = Action m () a
invoke :: Job m a -> Run a
invoke x = call x ()
leaf :: Run a -> Job m a
leaf = Action . const
event :: Int -> Run ()
event n = do
    pos <- getOffset
    lift (modify' (++ [(n,pos)]))

-- m is an ordinary family index. A continuation receives one ordinary
-- input. Its result can itself be an uninvoked action.
class Monad m where
    (>>=) :: Job m a -> Action m a b -> Job m b
infixl 1 >>=
class Alternative m where
    type Admits m a :: Constraint
    type Admits m a = ()
    (<|>) :: Admits m a => Job m a -> Job m a -> Job m a
infixl 3 <|>
class (Monad m, Alternative m) => Parser m where
    attempt :: Job m a -> Job m a

pure :: Action m a a
pure = Action return
liftStep :: (a -> b) -> Action m a b
liftStep f = Action (return . f)
join :: Job m (Job m a) -> Job m a
join x = leaf (do next <- invoke x
                  invoke next)
