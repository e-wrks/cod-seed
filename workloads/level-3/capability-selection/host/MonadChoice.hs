{-# LANGUAGE FunctionalDependencies #-}
module MonadChoice (Alternative(..), Choice, factory, runChoice, relay) where

-- No parser import. The policy and both actions are fixed at construction.
data Choice l r f t = Choice (f t -> f t -> f t) (f t) (f t)
factory :: (f t -> f t -> f t) -> (l -> f t) -> (r -> f t) -> l -> r -> Choice l r f t
factory combine left right p q = Choice combine (left p) (right q)
runChoice :: Choice l r f t -> f t
runChoice (Choice combine left right) = combine left right

infixl 3 <|>
class Alternative l r f t | l -> f t, r -> f t where
    (<|>) :: l -> r -> Choice l r f t
relay :: Alternative l r f t => l -> r -> Choice l r f t
relay l r = l <|> r
