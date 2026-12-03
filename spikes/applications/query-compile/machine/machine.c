/* Freestanding backend for a syntax-directed, resumable machine. One instance
   owns one invocation. All addresses, bindings and instruction targets are
   produced by the compiler or by the bounded decoders below. */
#include <stdint.h>
#include <stddef.h>

enum { PORT=16384, SOURCE=8192, NODES=8192, CODE=4096,
       SLOTS=256, STACK=256, DEPTH=192 };
enum { NEW, RUNNING, REQUEST, DONE, FAILED };
enum { E_PARSE=1,E_FUEL,E_LIMIT,E_LOWER,E_NAME,E_TYPE,E_WIRE,E_DENIED,E_REQUESTS,E_RETURN };
static int state, fault, here, fuel, calls_left, serial, pending_name, written;
static unsigned char buffer[PORT], source[SOURCE];
static int nsource;

static _Noreturn void fail(int why) {
    fault=why;
    state=FAILED;
    written=0;
    __builtin_trap();
}
/* Each instance owns a monotonic arena above the linker-placed stack and
   statics. Wasm addresses stay stable when linear memory acquires pages. */
enum { PAGE_BYTES=65536, MIN_PAGES=32, MAX_PAGES=128 };
extern unsigned char __heap_base;
static uintptr_t arena_top;
static unsigned limit_pages=MIN_PAGES;

static int ensure_pages(unsigned pages) {
    unsigned current=__builtin_wasm_memory_size(0);
    return pages<=current || __builtin_wasm_memory_grow(0,pages-current)!=(size_t)-1;
}
int configure_memory(int initial_pages,int max_pages) {
    if (state!=NEW || initial_pages<MIN_PAGES || max_pages>MAX_PAGES ||
        initial_pages>max_pages || __builtin_wasm_memory_size(0)>(unsigned)initial_pages)
        return -1;
    if (!ensure_pages((unsigned)initial_pages)) return -1;
    limit_pages=(unsigned)max_pages;
    return 0;
}
static void *allocate(size_t size,size_t alignment) {
    uintptr_t begin=(arena_top+alignment-1) & ~(alignment-1);
    uintptr_t limit=limit_pages*PAGE_BYTES;
    if (begin>limit || size>limit-begin) fail(E_LIMIT);
    uintptr_t end=begin+size;
    if (!ensure_pages((end+PAGE_BYTES-1)/PAGE_BYTES)) fail(E_LIMIT);
    arena_top=end;
    return (void *)begin;
}
enum { SIG_START,SIG_EFFECT,SIG_GRANT,SIG_DENY,SIG_RETURN };
enum { A_REJECT,A_INITIALIZE,A_YIELD,A_ACCEPT,A_REFUSE,A_PUBLISH };
struct move { int phase,action; };
#include "control.h"
static int transition(int signal) {
    struct move m=moves[state][signal];
    state=m.phase;
    if(m.action==A_REFUSE) fail(E_DENIED);
    return m.action;
}
static void charge(unsigned n) {
    if (n>(unsigned)fuel) { fuel=0; fail(E_FUEL); }
    fuel-=(int)n;
}
/* Some compiler primitives disappear for smaller grammars. */
#define STAGED static __attribute__((unused))
struct span { const unsigned char *ptr; int len; };
static int same(struct span a, struct span b) {
    if (a.len!=b.len) return 0;
    charge(a.len+1);
    for (int i=0;i<a.len;i++) if (a.ptr[i]!=b.ptr[i]) return 0;
    return 1;
}

/* Compact preorder tape. Failed alternatives restore both cursors. Fuel
   remains spent. Marked rules disappear, so direct children form an interval. */
enum { G_ALTS,G_ALT,G_OPTION,G_REPEAT0,G_REPEAT1,G_NONTERMINAL,G_LITERAL,G_INCLUSION };
struct production { int kind, base, count; const unsigned char *text; };
struct range { int lo,hi; };
#include "grammar.h"
struct node { int rule,start,end,after; };
static struct node nodes[NODES];
static int nnode, pos, farthest;
static int match(int g, int depth);
static int parse_rule(int rule, int depth) {
    int saved=nnode, start=pos;
    if (visible[rule]) {
        if (nnode==NODES) fail(E_LIMIT);
        nodes[nnode++]=(struct node){rule,pos,0,0};
    }
    if (!match(roots[rule],depth+1)) { pos=start; nnode=saved; return 0; }
    if (visible[rule]) { nodes[saved].after=nnode; nodes[saved].end=pos; }
    return 1;
}
static int match(int g, int depth) {
    charge(1);
    if (depth>DEPTH) fail(E_LIMIT);
    const struct production p=grammar[g];
    int start=pos, saved=nnode;
    switch (p.kind) {
    case G_ALTS:
        for (int j=0;j<p.count;j++) if (match(edge[p.base+j],depth+1)) return 1;
        break;
    case G_ALT:
        for (int j=0;j<p.count;j++) if (!match(edge[p.base+j],depth+1)) goto miss;
        return 1;
    case G_NONTERMINAL: return parse_rule(p.base,depth);
    case G_OPTION: (void)match(edge[p.base],depth+1); return 1;
    case G_REPEAT0: case G_REPEAT1: {
        int count=0, last;
        do {
            last=pos;
            if (!match(edge[p.base],depth+1)) break;
            if (last==pos) fail(E_LOWER);
            count++;
        } while (1);
        return p.kind==G_REPEAT0 || count>0;
    }
    case G_LITERAL:
        if (p.count<=nsource-pos && same((struct span){source+pos,p.count},
                                         (struct span){p.text,p.count})) { pos+=p.count; return 1; }
        break;
    case G_INCLUSION:
        if (pos<nsource) for (int j=0;j<p.count;j++) {
            struct range r=ranges[p.base+j];
            if (r.lo<=source[pos] && source[pos]<=r.hi) { pos++; return 1; }
        }
        break;
    }
miss:
    if (pos>farthest) farthest=pos;
    pos=start; nnode=saved; return 0;
}
STAGED struct span lexeme(int parent, int rule) {
    int found=-1;
    for (int i=parent+1;i<nodes[parent].after;i=nodes[i].after) {
        charge(1);
        if (nodes[i].rule==rule) {
            if (found>=0) fail(E_LOWER);
            found=i;
        }
    }
    if (found<0) fail(E_LOWER);
    return (struct span){source+nodes[found].start,nodes[found].end-nodes[found].start};
}

/* Immutable value arena. Lists hold handles; records hold alternating string
   keys and handles. Nothing contains a guest-controlled address. */
enum { V_NULL,V_FALSE,V_TRUE,V_INT,V_STR,V_ARRAY,V_RECORD };
struct value {
    int kind;
    uint32_t number;
    struct span text;
    int *items;
    int len;
};
/* The three singleton values use immediate handles. Other handles are
   arena offsets produced by make() and never supplied by the guest. */
static struct value value_at(int handle) {
    if (handle<=V_TRUE) return (struct value){.kind=handle};
    return *(const struct value *)(uintptr_t)handle;
}
static int make(struct value v) {
    charge(1);
    struct value *stored=allocate(sizeof *stored,_Alignof(struct value));
    *stored=v;
    return (int)(uintptr_t)stored;
}
static int string_value(struct span s) { return make((struct value){.kind=V_STR,.text=s}); }
static int number(uint32_t n) { return make((struct value){.kind=V_INT,.number=n}); }
STAGED int integer_literal(struct span s) {
    uint32_t n=0;
    if (!s.len) fail(E_LOWER);
    for (int i=0;i<s.len;i++) {
        unsigned d=s.ptr[i]-'0';
        if (d>9 || n>(UINT32_MAX-d)/10) fail(E_TYPE);
        n=10*n+d;
    }
    return number(n);
}
static int *reserve_edges(int n) {
    charge(n+1);
    return allocate((size_t)n*sizeof(int),_Alignof(int));
}
static struct value typed(int id,int kind) {
    struct value v=value_at(id);
    if (v.kind!=kind) fail(E_TYPE);
    return v;
}
static int equal(int x,int y) {
    struct value a=value_at(x),b=value_at(y);
    if (a.kind!=b.kind) return 0;
    if (a.kind==V_STR) return same(a.text,b.text);
    if (a.kind==V_INT) return a.number==b.number;
    return x==y;
}
static int find_key(struct value obj,int key) {
    typed(key,V_STR);
    for (int i=0;i<obj.len;i+=2) {
        charge(1);
        if (equal(obj.items[i],key)) return i;
    }
    return -1;
}
static int extend(int collection,int key,int item) {
    int kind=key<0 ? V_ARRAY : V_RECORD;
    struct value a=typed(collection,kind);
    if (key>=0 && find_key(a,key)>=0) fail(E_TYPE);
    int *items=reserve_edges(a.len+(key<0?1:2));
    for (int i=0;i<a.len;i++) items[i]=a.items[i];
    int end=a.len;
    if (key>=0) items[end++]=key;
    items[end++]=item;
    return make((struct value){.kind=kind,.items=items,.len=end});
}
static int get(int obj,int key) {
    struct value a=value_at(obj);
    if (a.kind==V_RECORD) {
        int i=find_key(a,key);
        return i<0 ? V_NULL : a.items[i+1];
    }
    if (a.kind==V_ARRAY) {
        if (value_at(key).kind==V_STR && same(value_at(key).text,(struct span){(const unsigned char*)"length",6}))
            return number(a.len);
        uint32_t i=typed(key,V_INT).number;
        return i<(unsigned)a.len ? a.items[i] : V_NULL;
    }
    fail(E_TYPE);
}

/* Typed wire values use a tag and little-endian u32 lengths. Incoming strings
   are copied before the scratch port is reused. Every read/write is bounded. */
static int cursor,end_wire;
static uint32_t take32(void) {
    if (end_wire-cursor<4) fail(E_WIRE);
    uint32_t v=0;
    for(int i=0;i<4;i++) v|=(uint32_t)buffer[cursor++]<<(8*i);
    return v;
}
/* Reject overlong UTF-8, surrogate scalars and values above U+10FFFF.
   The caller charges the byte length before examining the string. */
static int valid_utf8(const unsigned char *p, unsigned size) {
    for (unsigned i=0;i<size;) {
        unsigned a=p[i++], low=128, high=191, count;
        if (a<128) continue;
        if (a>=194 && a<=223) count=1;
        else if (a>=224 && a<=239) {
            count=2;
            if (a==224) low=160;
            if (a==237) high=159;
        } else if (a>=240 && a<=244) {
            count=3;
            if (a==240) low=144;
            if (a==244) high=143;
        } else return 0;
        if (count>size-i || p[i]<low || p[i]>high) return 0;
        i++;
        while (--count) { if ((p[i++]&192)!=128) return 0; }
    }
    return 1;
}
static int decode(int depth) {
    charge(1);
    if (depth>48 || cursor>=end_wire) fail(E_WIRE);
    int kind=buffer[cursor++];
    if (kind<=V_TRUE) return kind;
    if (kind==V_INT) return number(take32());
    if (kind==V_STR) {
        uint32_t n=take32();
        if (n>(unsigned)(end_wire-cursor)) fail(E_WIRE);
        charge(n);
        if (!valid_utf8(buffer+cursor,n)) fail(E_WIRE);
        unsigned char *text=allocate(n,1);
        for (uint32_t i=0;i<n;i++) text[i]=buffer[cursor++];
        return string_value((struct span){text,(int)n});
    }
    if (kind!=V_ARRAY && kind!=V_RECORD) fail(E_WIRE);
    uint32_t count=take32();
    if (count>(unsigned)(end_wire-cursor)) fail(E_WIRE);
    int len=(int)count*(kind==V_ARRAY?1:2);
    int *items=reserve_edges(len);
    struct value a={.kind=kind,.items=items};
    for (int i=0;i<len;) {
        if (kind==V_RECORD) {
            int k=decode(depth+1);
            if (find_key(a,k)>=0) fail(E_WIRE);
            items[i++]=k;
        }
        items[i++]=decode(depth+1);
        a.len=i;
    }
    return make(a);
}
static int read_value(int offset,int size) {
    cursor=offset; end_wire=offset+size;
    int x=decode(0);
    if (cursor!=end_wire) fail(E_WIRE);
    return x;
}
static void write_byte(unsigned char b) {
    if (written==PORT) fail(E_LIMIT);
    buffer[written++]=b;
}
static void write32(uint32_t n) {
    for(int i=0;i<4;i++) { write_byte(n&255); n>>=8; }
}
static void encode(int x,int depth) {
    charge(1);
    if (depth>48) fail(E_LIMIT);
    struct value a=value_at(x);
    write_byte(a.kind);
    if (a.kind==V_INT) write32(a.number);
    else if (a.kind==V_STR) {
        charge(a.text.len); write32(a.text.len);
        for (int i=0;i<a.text.len;i++) write_byte(a.text.ptr[i]);
    } else if (a.kind==V_ARRAY || a.kind==V_RECORD) {
        write32(a.kind==V_ARRAY?a.len:a.len/2);
        for (int i=0;i<a.len;i++) encode(a.items[i],depth+1);
    }
}
enum op { OP_CONST,OP_STORE,OP_LOAD,OP_DONE,OP_FALSE_JUMP,OP_JUMP,
          OP_ITER,OP_NEXT,OP_EQ,OP_NOT,OP_ARRAY,OP_RECORD,OP_GET,OP_APPEND,OP_PUT,
          OP_INCLUDES,OP_SIZE,OP_UNIQUE,OP_PRESENT_JUMP,OP_REQUEST };
struct instruction { int op,arg,slot,location; };
static struct instruction code[CODE];
static struct span names[SLOTS];
static int readonly[SLOTS],slots[SLOTS],scope_base[SLOTS],level,names_used,used_code;
static int emit(int op,int arg) {
    charge(1);
    if (used_code==CODE) fail(E_LIMIT);
    code[used_code]=(struct instruction){op,arg,0,here};
    return used_code++;
}
static int lookup(struct span name,int base) {
    for (int i=names_used-1;i>=base;i--) if (same(names[i],name)) return i;
    return -1;
}
static int declare(struct span name,int constant) {
    if (lookup(name,scope_base[level])>=0) fail(E_NAME);
    if (names_used==SLOTS) fail(E_LIMIT);
    readonly[names_used]=constant; names[names_used]=name; return names_used++;
}
STAGED int resolve(struct span name,int writing) {
    int i=lookup(name,0);
    if(i<0 || (writing && readonly[i])) fail(E_NAME);
    return i;
}
STAGED void enter_scope(void) {
    if(level+1==SLOTS) fail(E_LIMIT);
    scope_base[++level]=names_used;
}
STAGED void leave_scope(void) { names_used=scope_base[level--]; }
#include "lower.h"
#include "input.h"

static int stack[STACK],sp,pc;
struct iterator { struct value list; int next; };
static struct iterator iterators[STACK];
static int loops;
static int pop(void) { if(!sp) fail(E_LOWER); return stack[--sp]; }
static void push(int x) { if(sp==STACK) fail(E_LIMIT); stack[sp++]=x; }
static int truth(int x) { if(x!=V_TRUE && x!=V_FALSE) fail(E_TYPE); return x==V_TRUE; }
static int run(void) {
    while(pc<used_code) {
        struct instruction ins=code[pc++];
        here=ins.location; charge(1);
        int a,b,k;
        switch(ins.op) {
        case OP_CONST: push(ins.arg); break;
        case OP_LOAD: push(slots[ins.arg]); break;
        case OP_STORE: slots[ins.arg]=pop(); break;
        case OP_PRESENT_JUMP:
            a=pop(); if(a!=V_NULL) { push(a); pc=ins.arg; } break;
        case OP_FALSE_JUMP: if(!truth(pop())) pc=ins.arg; break;
        case OP_JUMP: pc=ins.arg; break;
        case OP_ITER:
            if(loops==STACK) fail(E_LIMIT);
            iterators[loops++]=(struct iterator){typed(pop(),V_ARRAY),0}; break;
        case OP_NEXT: {
            if(!loops) fail(E_LOWER);
            struct iterator *it=&iterators[loops-1];
            if(it->next==it->list.len) { loops--; pc=ins.arg; }
            else slots[ins.slot]=it->list.items[it->next++];
            break;
        }
        case OP_EQ: b=pop(); a=pop(); push(equal(a,b)?V_TRUE:V_FALSE); break;
        case OP_NOT: push(truth(pop())?V_FALSE:V_TRUE); break;
        case OP_ARRAY: push(make((struct value){.kind=V_ARRAY})); break;
        case OP_RECORD: push(make((struct value){.kind=V_RECORD})); break;
        case OP_GET: k=pop(); a=pop(); push(get(a,k)); break;
        case OP_APPEND: b=pop(); a=pop(); push(extend(a,-1,b)); break;
        case OP_PUT: b=pop(); k=pop(); a=pop(); push(extend(a,k,b)); break;
        case OP_SIZE: push(number(typed(pop(),V_ARRAY).len)); break;
        case OP_UNIQUE: {
            struct value list=typed(pop(),V_ARRAY);
            int *items=reserve_edges(list.len);
            int kept=0;
            for(int i=0;i<list.len;i++) {
                int item=list.items[i], j=0;
                for(;j<kept;j++) { charge(1); if(equal(item,items[j])) break; }
                if(j==kept) items[kept++]=item;
            }
            push(make((struct value){.kind=V_ARRAY,.items=items,.len=kept})); break;
        }
        case OP_INCLUDES: {
            b=pop(); struct value list=typed(pop(),V_ARRAY);
            int found=V_FALSE;
            for(int i=0;i<list.len;i++) {
                charge(1);
                if(equal(list.items[i],b)) { found=V_TRUE; break; }
            }
            push(found); break;
        }
        case OP_REQUEST:
            if(!calls_left) fail(E_REQUESTS);
            if(transition(SIG_EFFECT)!=A_YIELD) fail(E_DENIED);
            a=pop(); typed(a,V_RECORD);
            written=0; encode(a,0); calls_left--; serial++;
            pending_name=ins.arg; return state;
        case OP_DONE:
            if(transition(SIG_RETURN)!=A_PUBLISH) fail(E_DENIED);
            written=0; encode(pop(),0); return state;
        default: fail(E_LOWER);
        }
    }
    fail(E_RETURN);
}
int start(int source_len,int value_len,int budget,int requests) {
    if(transition(SIG_START)!=A_INITIALIZE) return -1;
    if(source_len<0 || source_len>SOURCE || value_len<=0 || value_len>PORT-source_len ||
       budget<1 || budget>2000000 || requests<0 || requests>64) fail(E_LIMIT);
    fuel=budget; calls_left=requests; charge(source_len);
    for(int i=0;i<source_len;i++) source[i]=buffer[i];
    nsource=source_len;
    arena_top=(uintptr_t)&__heap_base;
    int input=read_value(source_len,value_len);
    if(!parse_rule(0,0) || pos!=nsource) { here=farthest>pos?farthest:pos; fail(E_PARSE); }
    if(nnode==0 || nodes[0].after!=nnode) fail(E_LOWER);
    slots[declare((struct span){(const unsigned char*)INPUT_NAME,sizeof(INPUT_NAME)-1},1)]=input;
#include "globals.h"
    lower(0);
    return run();
}
int resume(int id,int size) {
    if(serial!=id || transition(SIG_GRANT)!=A_ACCEPT) return -1;
    if(size<1 || size>PORT) fail(E_LIMIT);
    push(read_value(0,size)); return run();
}
int deny(int id) {
    if(serial!=id) return -1;
    (void)transition(SIG_DENY); return -1;
}
unsigned char *port(void) { return buffer; }
int out_size(void) { return written; }
int error(void) { return fault; }
int location(void) { return here; }
int remaining(void) { return fuel; }
int ticket(void) { return serial; }
const unsigned char *tool_at(void) { return value_at(pending_name).text.ptr; }
int tool_len(void) { return value_at(pending_name).text.len; }
