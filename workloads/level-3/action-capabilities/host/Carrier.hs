module Carrier where
import Control.Exception (evaluate)
import GHC.Exts.Heap
import Factory
import Family ((<|>))

-- Observe the outer closure only, after construction and before invocation.
sample :: String -> a -> IO ()
sample name x = do
    ready <- evaluate x
    closure <- getClosureData ready
    putStrLn (name ++ " " ++ show (tipe (info closure),length (allClosures closure)))

main :: IO ()
main = do
    sample "fixed" (wrapped False)
    sample "configured" (wrapped True)
    sample "packed-fixed" (hidden False)
    sample "packed-configured" (hidden True)
    sample "choice" (wrapped False <|> wrapped True)
