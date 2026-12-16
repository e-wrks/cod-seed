{-# LANGUAGE FlexibleInstances, MultiParamTypeClasses, TypeSynonymInstances #-}
module Conflict where
import Operations
import Family (Parsing, Run, parse, predicate)

newtype Dual = Dual (Run Bool)
instance Presents Dual Gate Run Bool where present (Dual x) = predicate x
instance Presents Dual Parsing Run Bool where present (Dual x) = parse x
