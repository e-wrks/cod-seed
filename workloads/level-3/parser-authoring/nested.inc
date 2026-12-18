# Called with an outer session active at a nonzero cursor. Reuse its plan
# for another source, then inspect the inner receipt after scratch closes.
proc first(plan:const Plan in G, source:const SourceBytes in S, lines:const SourceLines in S, node:Node in N)
    -> Parsed[S,N] ∀[const owner G,const owner S,const owner N] {
    own region run:ParseRun <- fresh_run(32:UInt64);
    const ref candidate = make Node in run {
        extent <- make ByteSpan { first <- 0:UInt64; past <- 0:UInt64 }
        name <- make ByteSpan { first <- 0:UInt64; past <- 0:UInt64 }
        value <- make ByteSpan { first <- 0:UInt64; past <- 0:UInt64 }
    };
    val past <- 0:UInt64;
    val kind <- 0:UInt64;
    val empty <- false;
    during(() => {{ receive(plan,source,candidate,node,past,kind,empty) }},
        source,lines,run.session,run.issue);
    assert kind != 0:UInt64;
    return {source -> input,node -> root,past -> past,kind -> kind,empty -> empty}
}
proc receive(plan:const Plan in G, source:const SourceBytes in S, candidate:Node in P, node:Node in N,
             ref past:UInt64 in A, ref kind:UInt64 in B, ref empty:bool in C) -> void
    ∀[const owner G,const owner S,const owner P,const owner N,const owner A,const owner B,const owner C] {
    effect @reject = () => { return };
    action parse:[view Destination[S,P,N] -> Parsed[S,N] ∀[const owner S,const owner P,const owner N]] with Parsing in G = plan;
    view target := destination(source,candidate,node);
    view entry := parse(target) where [N -> N,S -> S,P -> P];
    past <- entry.past;
    kind <- entry.kind;
    empty <- entry.empty
}
using "std:text-storage" { utf8_byte, utf8_size }
using "pcl" SourceLine
region Revision { ref bytes:SourceBytes, ref lines:SourceLines }
proc nested(plan:const Plan in G, text:const String in I) -> void ∀[const owner G,const owner I] {
    val saved <- offset();
    assert saved > 0:UInt64;
    val size <- utf8_size(text);
    own region revision:Revision <- make region {
        bytes = make SourceBytes(size, 0:UInt8)
        lines = make SourceLines(1:UInt64, make SourceLine { first <- 0:UInt64; past <- size })
    };
    for (i in 0:UInt64 .. size) { (revision.bytes[i] <- utf8_byte(text, i)):void };
    inspect_inner(plan,revision.bytes,revision.lines);
    assert saved == offset()
}
proc inspect_inner(plan:const Plan in G, source:SourceBytes in S, lines:const SourceLines in S)
    -> void ∀[const owner G,const owner S] {
    own region result:Result <- make region { node = make Node {
        extent <- make ByteSpan { first <- 0:UInt64; past <- 0:UInt64 }
        name <- make ByteSpan { first <- 0:UInt64; past <- 0:UInt64 }
        value <- make ByteSpan { first <- 0:UInt64; past <- 0:UInt64 }
    } };
    view item := first(plan,source,lines,result.node);
    trace(item);
    assert item.kind == 1:UInt64 && !item.empty;
    (result.node.value.past <- 77:UInt64):void;
    assert item.root.value.past == 77:UInt64 && item.past == 20:UInt64;
    assert item.input[item.root.value.first] == 65:UInt8;
    (source[16:UInt64] <- 90:UInt8):void;
    assert item.input[item.root.value.first] == 90:UInt8
}
