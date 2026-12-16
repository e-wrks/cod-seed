{-# LANGUAGE TypeFamilies #-}
module Producer (Reading, Gate, supply, parsed, predicate) where
import Prelude hiding (Monad, (>>=))
import qualified Prelude as P
import qualified Control.Applicative as A
import qualified Text.Megaparsec as M
import Contracts

data Gate
data Reading
sequenceJob :: Job m a -> Action m a b -> Job m b
sequenceJob x k = leaf (invoke x P.>>= call k)
instance Monad Gate where (>>=) = sequenceJob
instance Monad Reading where (>>=) = sequenceJob
instance Alternative Gate where
    type Admits Gate a = (a ~ Bool)
    x <|> y = leaf (do ok <- invoke x
                       if ok then return True else invoke y)
instance Alternative Reading where
    x <|> y = leaf (invoke x A.<|> invoke y)
instance Parser Reading where
    attempt = leaf . M.try . invoke

predicate :: Run Bool -> Job Gate Bool
predicate = leaf
parsed :: Run a -> Job Reading a
parsed = leaf

data Fixed = Fixed
newtype Configured = Configured Int
fixed :: Fixed -> Run Bool
fixed Fixed = event 10 >> return False
configured :: Configured -> Run Bool
configured (Configured n) = event n >> return True
supply :: Bool -> Job Reading Bool
supply select = if select then parsed (configured (Configured 20)) else parsed (fixed Fixed)
