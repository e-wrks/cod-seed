{-# LANGUAGE CPP, TypeFamilies, FunctionalDependencies, FlexibleInstances,
    UndecidableInstances, FlexibleContexts, ExistentialQuantification, ConstraintKinds #-}
module Pcl
    ( module MonadChoice, Run, Call(..), Leaf(..), Other(..), Predicate(..)
    , Packed, pack, Callable, erase, Mapped, mapRule, choose, observe
    , Evidence, Third(..), newLeaf, event
#ifndef EXTERNAL
    , Parent, Parser, Named(..)
#endif
#ifndef NOMINAL
    , Parses(..)
#endif
    ) where

import MonadChoice
import ForeignLeaf
import Data.Void
import Text.Megaparsec (ParsecT)
import Control.Monad.State.Strict (StateT, modify')
import qualified Control.Applicative as A

type Run = ParsecT Void String (StateT [Int] IO)
event :: Int -> Run ()
event tag = modify' (++ [tag])

class Call p t | p -> t where
    invoke :: p -> Run t
newtype Leaf t = Leaf (Run t)
newtype Other t = Other (Run t)
newtype Predicate = Predicate (Run Bool)
data Mapped p t u = Map (t -> u) p
instance Call (Leaf t) t where invoke (Leaf x) = x
instance Call (Other t) t where invoke (Other x) = x
instance Call (Third Run t) t where invoke (Third x) = x
instance Call Predicate Bool where invoke (Predicate x) = x
instance Call (Choice l r Run t) t where invoke = runChoice
instance Evidence p t => Call (Mapped p t u) u where
    invoke (Map f x) = f <$> observe x

#ifndef EXTERNAL
-- An explicit declaration of a parent, plus a named member.
data Parser t
type family Parent p
class (Call p t, Parent p ~ Parser t) => Named p t | p -> t where
    readRule :: p -> Run t
type instance Parent (Leaf t) = Parser t
type instance Parent (Other t) = Parser t
type instance Parent (Mapped p t u) = Parser u
type instance Parent (Choice l r Run t) = Parser t
instance Named (Leaf t) t where readRule = invoke
instance Named (Other t) t where readRule = invoke
instance Evidence p t => Named (Mapped p t u) u where readRule = invoke
instance (Evidence l t, Evidence r t) => Named (Choice l r Run t) t where readRule = invoke
#endif

#ifdef NOMINAL
type Evidence p t = Named p t
observe :: Evidence p t => p -> Run t
observe = readRule
-- Nominal admission of Third requires a receiver wrapper.
newtype Adapted t = Adapted (Third Run t)
type instance Parent (Adapted t) = Parser t
instance Call (Adapted t) t where invoke (Adapted x) = invoke x
instance Named (Adapted t) t where readRule = invoke
newLeaf :: Run t -> Adapted t
newLeaf = Adapted . Third
#else
class Call p t => Parses p t | p -> t where
    parseRule :: p -> Run t
type Evidence p t = Parses p t
observe :: Evidence p t => p -> Run t
observe = parseRule
instance Parses (Third Run t) t where parseRule = invoke
newLeaf :: Run t -> Third Run t
newLeaf = Third
#ifdef BRIDGE
instance {-# OVERLAPPABLE #-} (Call p t, Named p t) => Parses p t where parseRule = readRule
-- Ordinary direct implementation makes its use observable.
instance Parses (Other t) t where parseRule x = event 80 >> invoke x
#else
instance Parses (Leaf t) t where parseRule = invoke
instance Parses (Other t) t where parseRule = invoke
instance Evidence p t => Parses (Mapped p t u) u where parseRule = invoke
instance (Evidence l t, Evidence r t) => Parses (Choice l r Run t) t where parseRule = invoke
#endif
#endif

-- Two different public promises. The producer supplies the dictionary.
data Packed t = forall p. Evidence p t => Pack p
pack :: Evidence p t => p -> Packed t
pack = Pack
instance Call (Packed t) t where invoke (Pack x) = observe x
#ifdef EXTERNAL
instance Parses (Packed t) t where parseRule = invoke
#else
type instance Parent (Packed t) = Parser t
instance Named (Packed t) t where readRule = invoke
#endif
newtype Callable t = Callable (Run t)
erase :: Call p t => p -> Callable t
erase = Callable . invoke
instance Call (Callable t) t where invoke (Callable x) = x

mapRule :: Evidence p t => (t -> u) -> p -> Mapped p t u
mapRule = Map

choose :: (Evidence l t, Evidence r t) => l -> r -> Choice l r Run t
choose = factory (A.<|>) observe observe

instance {-# OVERLAPPABLE #-} (Evidence l t, Evidence r t) => Alternative l r Run t where
    (<|>) = choose
instance Alternative Predicate Predicate Run Bool where
    (<|>) = factory retry invoke invoke
      where retry x y = x >>= \ok -> if ok then pure True else y
