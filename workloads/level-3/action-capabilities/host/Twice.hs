module Twice (twice) where
import Operations (Monad((>>=)))
import Prelude hiding (Monad, (>>=))

twice :: Monad m => m a -> (a -> m b) -> (b -> m c) -> m c
twice x k h = x >>= k >>= h
