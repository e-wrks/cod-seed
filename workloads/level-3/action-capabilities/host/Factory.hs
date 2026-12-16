{-# LANGUAGE CPP, MultiParamTypeClasses, TypeFamilies, FlexibleInstances #-}
module Factory (wrapped, hidden, mapped, flag) where
import Family
import Pcl (Packed, pack, Call(..), event)
#ifdef EXTERNAL
import Pcl (Parses(..))
#else
import Pcl (Parent, Parser, Named(..))
#endif

-- Concrete receiver types and the choice between them are private.
data Fixed = Fixed
data Configured = Configured Int
instance Call Fixed Bool where invoke _ = event 10 >> return False
instance Call Configured Bool where invoke (Configured n) = event n >> return True
#ifdef EXTERNAL
instance Parses Fixed Bool where parseRule = Pcl.invoke
instance Parses Configured Bool where parseRule = Pcl.invoke
#else
type instance Parent Fixed = Parser Bool
type instance Parent Configured = Parser Bool
instance Named Fixed Bool where readRule = Pcl.invoke
instance Named Configured Bool where readRule = Pcl.invoke
#endif

wrapped :: Bool -> Action Parsing Run Bool
wrapped other = if other then fromRule (Configured 20) else fromRule Fixed
hidden :: Bool -> Packed Bool
hidden other = if other then pack (Configured 20) else pack Fixed
mapped :: Action Parsing Run Int
mapped = select (wrapped False) (Family.pure . fromEnum)
flag :: Action Gate Run Bool
flag = predicate (event 10 >> return False)
