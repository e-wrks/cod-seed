proc examine(first:bool, second:bool, view cached:Roots[X,X], view fresh:Roots[Y,Y])
    -> void ∀[const owner X, const owner Y] {
    view a := span(first, second, cached, fresh);
    val x <- equalIfShared(a.before, a.after);
}
