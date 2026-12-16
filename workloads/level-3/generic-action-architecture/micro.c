// Native layout and dispatch control only. Process-local entries never go to disk.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct { uint64_t locator, invoke; } Selection;
typedef struct { Selection target; uint64_t choose; } Witnessed;
typedef struct { uint64_t locator, dispatch; } Compact;
typedef struct { uint64_t invoke, choose; } Entry;
typedef struct { uint64_t bits[2]; } Backing;
typedef struct { const Backing *base; } Owner;
static const Entry operations[] = {{0,0},{0,1},{1,0},{1,1}};
static unsigned calls[2], choices, reads;

static uint64_t invoke(const Owner *owner, Selection s) {
    assert(s.locator < 2 && s.invoke < 2);
    ++calls[s.invoke];
    uint64_t n = owner->base->bits[s.locator];
    return s.invoke == 0 ? n : n + 1;
}
static uint64_t choose(const Owner *owner, uint64_t method, Selection a, Selection b) {
    assert(method < 2);
    ++choices;
    return invoke(owner, method == 0 ? a : b);
}
static uint64_t run(const Owner *owner, Compact a, Selection b) {
    assert(a.dispatch < 4);
    ++reads;
    const Entry e = operations[a.dispatch];
    return choose(owner,e.choose,(Selection){a.locator,e.invoke},b);
}

int main(void) {
    Backing initial = {{17,30}}, moved;
    Owner owner = {&initial};
    Selection x = {0,0}, y = {1,1};
    const Witnessed first = {x,0}, last = {x,1};
    assert(!memcmp(&first.target,&last.target,sizeof x));
    assert(invoke(&owner,first.target) == invoke(&owner,last.target));
    // One invocation tuple cannot answer which of the two legal
    // operation entries was bound. Keep the method at each static use.
    assert(choose(&owner,0,x,y)==17 && choose(&owner,1,x,y)==31);
    // Give the same invocation distinct table indices at binding.
    Compact slot = {0,0};
    const Compact saved = slot;
    slot = (Compact){0,1};
    moved = initial;
    initial.bits[0] = 0;
    owner.base = &moved;
    assert(run(&owner,saved,y)==17 && run(&owner,slot,y)==31);
    assert(choose(&owner,first.choose,first.target,y)==17);
    assert(choose(&owner,last.choose,last.target,y)==31);
    // A second receiver can be stored under the first policy.
    slot = (Compact){1,2};
    assert(run(&owner,slot,x)==31 && run(&owner,saved,y)==17);
    assert(calls[0]==6 && calls[1]==4 && choices==8 && reads==4);
    printf("selection=%zu explicit=%zu compact=%zu table=%zu calls=%u/%u choices=%u lookups=%u\n",
        sizeof x,sizeof first,sizeof slot,sizeof operations,calls[0],calls[1],choices,reads);
}
