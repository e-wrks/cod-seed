{-# LANGUAGE FlexibleInstances, FlexibleContexts, MultiParamTypeClasses, TypeSynonymInstances #-}
module Family
    ( Action, Gate, Ordinary, Parsing, Run, Alternative((<|>)), Monad((>>=))
    , Presents(present), invoke, pure, ordinary, join, forget, predicate, parse, fromRule
    , attempt, relay, choose, select, legacy, legacyGate, observation
    ) where

import Prelude hiding (Monad, (>>=), pure)
import qualified Prelude as P
import qualified Control.Applicative as A
import qualified Text.Megaparsec as M
import Operations
import Pcl (Run, Evidence, observe, Packed)
import Twice (twice)

data Parsing
instance Monad (Action Parsing Run) where
    Action x >>= k = Action (x P.>>= invoke . k)
instance Presents (Packed a) Parsing Run a where present = fromRule
instance Alternative Parsing Run a where
    l <|> r = choose (present l) (present r)

choose :: Action Parsing Run a -> Action Parsing Run a -> Action Parsing Run a
choose (Action p) (Action q) = Action (p A.<|> q)
attempt :: Action Parsing Run a -> Action Parsing Run a
attempt (Action p) = Action (M.try p)
fromRule :: Evidence p a => p -> Action Parsing Run a
fromRule = parse . observe
parse :: Run a -> Action Parsing Run a
parse = Action
predicate :: Run Bool -> Action Gate Run Bool
predicate = Action
forget :: Action k Run a -> Action Ordinary Run a
forget = Action . invoke
observation :: Action Ordinary Run a -> Action Ordinary Run a
observation x = twice x pure pure

-- An independent choice relay uses only its public Alternative proof.
relay :: (Presents l k m a, Presents r k m a, Alternative k m a) => l -> r -> Action k m a
relay l r = l <|> r
select :: Monad f => f a -> (a -> f b) -> f b
select = (>>=)

-- Legacy Boolean actions are a distinct input. An arbitrary erased action
-- cannot reach this entry without an explicit interpretation.
newtype Legacy = Legacy (Run Bool)
legacy :: Run Bool -> Legacy
legacy = Legacy
legacyGate :: Legacy -> Action Gate Run Bool
legacyGate (Legacy p) = predicate p
instance Presents Legacy Gate Run Bool where present = legacyGate
