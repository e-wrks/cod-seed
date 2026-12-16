{-# LANGUAGE RoleAnnotations, FlexibleInstances, MultiParamTypeClasses,
    FunctionalDependencies #-}
module Operations where

import Prelude hiding (Monad, (>>=), pure)
import qualified Prelude as P

-- The family index is nominal, including at storage and return boundaries.
type role Action nominal nominal nominal
newtype Action k m a = Action { invoke :: m a }
data Ordinary
data Gate

class Monad f where
    (>>=) :: f a -> (a -> f b) -> f b
infixl 1 >>=

instance P.Monad m => Monad (Action Ordinary m) where
    Action x >>= k = Action (x P.>>= invoke . k)
instance P.Monad m => Monad (Action Gate m) where
    Action x >>= k = Action (x P.>>= invoke . k)

-- Bind supplies the family to pure. ordinary commits to a concrete default.
pure :: Applicative m => a -> Action k m a
pure = Action . P.pure
ordinary :: Applicative m => a -> Action Ordinary m a
ordinary = pure
join :: Monad f => f (f a) -> f a
join x = x >>= id

-- Presentation and choice are separate. In particular, Gate Int has bind.
class Presents p k m a | p -> k m a where
    present :: p -> Action k m a
instance Presents (Action k m a) k m a where present = id
class Alternative k m a where
    (<|>) :: (Presents l k m a, Presents r k m a) => l -> r -> Action k m a
infixl 3 <|>
instance P.Monad m => Alternative Gate m Bool where
    l <|> r = Action (invoke (present l) P.>>= \b -> if b then P.pure True else invoke (present r))
