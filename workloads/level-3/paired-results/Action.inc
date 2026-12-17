proc inspect(action cache:[-> Roots[X,X]] with Parsing in G, action parse:[-> Roots[Y,Y]] with Parsing in G) -> bool ∀[owner G,const owner X,const owner Y] {
    action left:[-> [const owner N within (X,Y)] Roots[N,N]] with Parsing in G = cache;
    action right:[-> [const owner N within (X,Y)] Roots[N,N]] with Parsing in G = parse;
    action read = left <|> right;
    view pair := read();
    return sameAtom(pair.before,pair.after)
}
