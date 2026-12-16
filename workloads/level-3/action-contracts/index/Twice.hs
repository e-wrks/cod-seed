module Twice (twice) where
import Prelude hiding (Monad, (>>=))
import Contracts (Action, Job, Monad((>>=)))

twice :: Monad m => Job m a -> Action m a b -> Action m b c -> Job m c
twice x k h = x >>= k >>= h
