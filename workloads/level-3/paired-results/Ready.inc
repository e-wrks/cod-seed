action cache:[-> Roots[X,X]] with Parsing in g = cachedLeaf;
action parse:[-> Roots[Y,Y]] with Parsing in g = freshLeaf;
action left:[-> [const owner N within (X,Y)] Roots[N,N]] with Parsing in g = cache;
action right:[-> [const owner N within (X,Y)] Roots[N,N]] with Parsing in g = parse;
action read = left <|> right;
view a := read();
val x <- sameAtom(a.before, a.after);
