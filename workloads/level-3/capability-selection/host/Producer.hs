module Producer (rule, opaque) where
import Pcl

rule :: Bool -> Packed Bool
rule second
    | second = pack (Other (event 10 >> pure False))
    | otherwise = pack (Leaf (event 10 >> pure False))

opaque :: Bool -> Callable Bool
opaque = erase . rule
