// Independent image-side comparison. Compile twice with opposite entry order.
// These files are a cost model only. The real DBMR tests use saved.py.
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint64_t locator, tag; } Stored;
typedef struct { uint64_t first, last; } Body;
typedef uint64_t (*Entry)(const Body *);
typedef struct { uint64_t tag; Entry invoke; } Definition;
static uint64_t first(const Body *b) { return b->first; }
static uint64_t last(const Body *b) { return b->last; }
#ifdef READER
static uint64_t extra(const Body *b) { (void)b; abort(); }
#endif
enum { Count = 256, Types = 2 };
// The two direct tags measured for Desk at the pinned package and branch.
#define LEFT  UINT64_C(0xdae597dc6fddbc80)
#define RIGHT UINT64_C(0xa5b183577cab8779)
static const Definition executable[] = {
#ifdef READER
    {UINT64_C(0xd900000000000000), extra}, {RIGHT, last}, {LEFT, first}
#else
    {LEFT, first}, {RIGHT, last}
#endif
};
static unsigned probes;
static Entry resolve(uint64_t tag) {
    for (size_t i = 0; i < sizeof executable / sizeof *executable; ++i) {
        ++probes;
        if (executable[i].tag == tag) return executable[i].invoke;
    }
    return NULL;
}

int main(void) {
    const Body b = {17, 43};
    Stored entries[Count];
    uint64_t keys[Types] = {LEFT, RIGHT};
    for (unsigned indexed = 0; indexed < 2; ++indexed) {
        const char *path = indexed ? "indexed" : "direct";
#ifdef READER
        FILE *file = fopen(path, "rb");
        Entry prepared[Types] = {0};
        assert(file);
        probes = 0;
        if (indexed) {
            assert(fread(keys,sizeof keys,1,file) == 1);
            for (size_t i = 0; i < Types; ++i) {
                prepared[i] = resolve(keys[i]);
                assert(prepared[i]);
            }
        }
        assert(fread(entries,sizeof entries,1,file) == 1 && fgetc(file)==EOF);
        for (size_t i = 0; i < Count; ++i) {
            assert(entries[i].locator == 0);
            if (indexed) assert(entries[i].tag < Types);
            else assert(resolve(entries[i].tag));
        }
        unsigned open_cost = probes;
        for (size_t i = 0; i < Count; ++i) {
            Entry run = indexed ? prepared[entries[i].tag] : resolve(entries[i].tag);
            assert(run(&b + entries[i].locator) == ((i % 2) ? 43 : 17));
        }
        printf("%s rows %d storage %ld prepared %zu open comparisons %u invoke comparisons %u\n",
            path, Count, ftell(file), indexed ? sizeof prepared : (size_t)0, open_cost, probes-open_cost);
#else
        FILE *file = fopen(path, "wb");
        assert(file);
        if (indexed) assert(fwrite(keys,sizeof keys,1,file) == 1);
        for (size_t i = 0; i < Count; ++i) {
            assert(resolve(keys[i%2])(&b) == (i%2 ? 43 : 17));
            entries[i] = (Stored){0, indexed ? i%2 : keys[i%2]};
        }
        assert(probes > 0);
        assert(fwrite(entries,sizeof entries,1,file) == 1);
#endif
        assert(fclose(file)==0);
    }
}
