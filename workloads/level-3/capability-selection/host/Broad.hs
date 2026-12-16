{-# LANGUAGE MultiParamTypeClasses, FlexibleInstances, UndecidableInstances, FlexibleContexts #-}
-- Losing control. Specializing Bool outranks the general parser before
-- the parser evidence has a chance to disambiguate.
module Broad where
import Pcl
class Fallback l r t where
    broad :: l -> r -> Run t
instance {-# OVERLAPPABLE #-} (Evidence l t, Evidence r t) => Fallback l r t where
    broad x y = invoke (choose x y)
instance (Call l Bool, Call r Bool) => Fallback l r Bool where
    broad x y = invoke x >>= \ok -> if ok then pure True else invoke y
