module ForeignLeaf (Third(..)) where
-- Owned by a third party, with no parser or protocol dependency.
newtype Third f t = Third (f t)
