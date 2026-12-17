// Comparison only. This image has one invocation and two legal policies.
// The graph holds small immutable identifiers. No code addresses are serialized.
#include <assert.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef struct { uint64_t locator, tag; } Slot;
typedef struct { uint64_t locator, invoke, operation; } Split;
typedef struct { uint64_t bits[3]; } Region;
typedef struct { const Region *region; } Owner;
typedef struct { uint64_t word; bool ok; } Answer;
typedef Answer (*Invoke)(const Owner *,uint64_t);
typedef Slot (*Operation)(Slot,Slot);
typedef struct { uint64_t id; Invoke invoke; Operation operation; } Entry;
// Stable IDs assigned here stand in for checked schema identities.
enum { plain=503, first=601, last=709 };
static size_t lookups, probes, calls, compositions;
static Answer read_word(const Owner *o,uint64_t i) {
    ++calls;
    assert(i<3);
    return (Answer){o->region->bits[i],o->region->bits[i]!=0};
}
static Slot left(Slot a,Slot b) { (void)b; ++compositions; return a; }
static Slot right(Slot a,Slot b) { (void)a; ++compositions; return b; }
static const Entry image[] = {
#ifdef READER
    {999,read_word,NULL},{last,read_word,right},{plain,read_word,NULL},{first,read_word,left}
#else
    {first,read_word,left},{plain,read_word,NULL},{last,read_word,right}
#endif
};
static const Entry *lookup(uint64_t id) {
    ++lookups;
    const Entry *match=NULL;
    for (size_t i=0;i<sizeof image/sizeof *image;++i) {
        ++probes;
        if (image[i].id==id) {
            if (match) return NULL;
            match=&image[i];
        }
    }
    return match;
}
static Answer run(const Owner *owner,Slot a) {
    const Entry *e=lookup(a.tag);
    assert(e && e->invoke);
    return e->invoke(owner,a.locator);
}
static bool resolve_pair(Slot a,Slot b,Slot *out) {
    const Entry *l=lookup(a.tag),*r=lookup(b.tag);
    if (!l || !r || (l->operation && r->operation && l->id!=r->id)) return false;
    Operation op=l->operation ? l->operation : r->operation;
    if (!op) return false;
    *out=op(a,b);
    return true;
}
int main(void) {
    Slot graph[2]={{0,first},{0,last}};
#ifdef READER
    FILE *file=fopen("slots","rb");
    assert(file && fread(graph,sizeof graph,1,file)==1);
#else
    FILE *file=fopen("slots","wb");
    assert(file && fwrite(graph,sizeof graph,1,file)==1);
#endif
    assert(!fclose(file));
    assert(graph[0].tag==first && graph[1].tag==last);
    Region initial={{17,31,43}},moved=initial;
    Owner owner={&initial};
    Slot x=graph[0],y=graph[1],fresh={2,plain},answer={0,0};
    graph[0].locator=graph[1].locator=1;
    owner.region=&moved;
    memset(&initial,0,sizeof initial);
    assert(run(&owner,x).word==17 && run(&owner,y).word==17);
    assert(run(&owner,graph[0]).word==31 && run(&owner,graph[1]).word==31);
    assert(resolve_pair(x,fresh,&answer) && run(&owner,answer).word==17);
    assert(resolve_pair(y,fresh,&answer) && run(&owner,answer).word==43);
    assert(resolve_pair(fresh,x,&answer) && run(&owner,answer).word==43);
    assert(resolve_pair(fresh,y,&answer) && run(&owner,answer).word==17);
    printf("model slot=%zu split=%zu entry=%zu table=%zu calls=%zu operations=%zu lookups=%zu probes=%zu\n",
        sizeof(Slot),sizeof(Split),sizeof(Entry),sizeof image,calls,compositions,lookups,probes);
    assert(!resolve_pair(x,y,&answer) && !resolve_pair(y,x,&answer));
    assert(!resolve_pair((Slot){0,1},x,&answer));
    assert(!resolve_pair(fresh,fresh,&answer));
    assert(calls==8 && compositions==4);
    moved.bits[0]=0;
    assert(resolve_pair(x,fresh,&answer) && !run(&owner,answer).ok);
    assert(resolve_pair(y,fresh,&answer) && run(&owner,answer).word==43);
}
