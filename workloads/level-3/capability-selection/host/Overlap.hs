{-# LANGUAGE TypeFamilies, FlexibleInstances, MultiParamTypeClasses #-}
module Overlap where
import Pcl
data Dual a b = Dual
instance Call (Dual a b) Bool where invoke _ = pure False
type instance Parent (Dual a b) = Parser Bool
instance Named (Dual a b) Bool where readRule = invoke
instance Parses (Dual Int b) Bool where parseRule _ = pure False
instance Parses (Dual a Char) Bool where parseRule _ = pure True
bad :: Run Bool
bad = observe (Dual :: Dual Int Char)
