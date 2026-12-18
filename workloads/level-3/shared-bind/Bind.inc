
using "./Boundary.cod" advance;
data Bound[A,B,X,Y,owner G] <: Parsing {
    action first:[-> A] with Parsing throwing X in G,
    action next:[A -> B] with Parsing throwing Y in G,
}
const proc Bound[A,B,X,Y].(())() -> B throwing X | Y {
    val saved:Delivery[A] <- make Pending {};
    val answer:Delivery[B] <- make Pending {};
    advance(() => {{
        val a:Delivery[A] <- make Produced { value <- self.first() };
        (saved <- a):void
    }}, () => {{
        val b:Delivery[B] <- make Produced { value <- self.next(case saved of {
            Produced { val input <- value } -> input;
            _ -> throw
        }) };
        (answer <- b):void
    }});
    return case answer of {
        Produced { val item <- value } -> item;
        _ -> throw
    }
}
export knowhow Monad[Parsing] {
    export proc (>>=)(action x:[-> A] with Parsing throwing X in G,
                      action k:[A -> B] with Parsing throwing Y in G)
        -> action[-> B] with Parsing throwing X | Y in G ∀[A, B, X, Y, owner G] {
        return make Bound[A,B,X,Y] in G { first = x; next = k }
    }
}
