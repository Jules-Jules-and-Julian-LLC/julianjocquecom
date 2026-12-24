/* Majora's Mask actor-heap simulator: port of the allocator (src/boot/libc64/__osMalloc.c) plus the order in which
 * src/code/z_actor.c and z_room.c load and free overlays and actors. Checked against the real allocator by
 * test_alloc.c. Addresses are offsets from the start of the arena. */
#ifndef HEAPSIM_H
#define HEAPSIM_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXN 640
#define NACT 690
#define MAXA 255
#define AL16(x) (((x) + 15u) & ~15u)
enum { K_OTHER, K_OVL, K_INST, K_LEAK };
enum { T_NORMAL, T_ABSOLUTE, T_PERMANENT };
#ifndef ARENA_SIZE
#define ARENA_SIZE 0xA0000u /* stand-in: the true size depends on the scene file; see README */
#endif

typedef struct { uint32_t addr, size; int16_t id; uint8_t isFree, kind; } Node;
typedef struct { int n; uint32_t hdr; Node nd[MAXN]; } Heap;

static inline void h_init(Heap* h, uint32_t start, uint32_t size, uint32_t hdr) {
    h->n = 1; h->hdr = hdr;
    h->nd[0] = (Node){ start, (size & ~15u) - hdr, -1, 1, 0 };
}
static inline void h_insert(Heap* h, int at) {
    if (h->n >= MAXN) { fprintf(stderr, "node table full\n"); exit(2); }
    memmove(&h->nd[at + 1], &h->nd[at], sizeof(Node) * (size_t)(h->n - at));
    h->n++;
}
static inline uint32_t h_malloc(Heap* h, uint32_t size, int id, int kind) { /* __osMalloc */
    size = AL16(size);
    for (int i = 0; i < h->n; i++) {
        Node* c = &h->nd[i];
        if (c->isFree && c->size >= size) {
            uint32_t bs = size + h->hdr;
            if (bs < c->size) {
                uint32_t rest = c->size - bs, a = c->addr + bs;
                h_insert(h, i + 1);
                c = &h->nd[i];
                h->nd[i + 1] = (Node){ a, rest, -1, 1, 0 };
                c->size = size;
            }
            c->isFree = 0; c->id = (int16_t)id; c->kind = (uint8_t)kind;
            return c->addr + h->hdr;
        }
    }
    return 0;
}
static inline uint32_t h_mallocR(Heap* h, uint32_t size, int id, int kind) { /* __osMallocR */
    size = AL16(size);
    for (int i = h->n - 1; i >= 0; i--) {
        Node* c = &h->nd[i];
        if (c->isFree && c->size >= size) {
            uint32_t bs = size + h->hdr;
            if (bs < c->size) {
                uint32_t a = c->addr + (c->size - size);
                h_insert(h, i + 1);
                h->nd[i].size -= bs;
                h->nd[i + 1] = (Node){ a, size, -1, 0, 0 };
                i++;
            }
            c = &h->nd[i];
            c->isFree = 0; c->id = (int16_t)id; c->kind = (uint8_t)kind;
            return c->addr + h->hdr;
        }
    }
    return 0;
}
static inline int h_find(const Heap* h, uint32_t ptr) {
    uint32_t a = ptr - h->hdr;
    int lo = 0, hi = h->n - 1;
    while (lo <= hi) {
        int m = (lo + hi) >> 1;
        if (h->nd[m].addr == a) return m;
        if (h->nd[m].addr < a) lo = m + 1; else hi = m - 1;
    }
    return -1;
}
static inline void h_remove(Heap* h, int at) {
    memmove(&h->nd[at], &h->nd[at + 1], sizeof(Node) * (size_t)(h->n - at - 1));
    h->n--;
}
static inline void h_free(Heap* h, uint32_t ptr) { /* __osFree */
    int i = h_find(h, ptr);
    if (i < 0 || h->nd[i].isFree) return;
    h->nd[i].isFree = 1; h->nd[i].id = -1; h->nd[i].kind = 0;
    if (i + 1 < h->n && h->nd[i + 1].isFree) { h->nd[i].size += h->nd[i + 1].size + h->hdr; h_remove(h, i + 1); }
    if (i > 0 && h->nd[i - 1].isFree) { h->nd[i - 1].size += h->nd[i].size + h->hdr; h_remove(h, i); }
}

/* ---- actor types (from data/actors.txt) ---- */
static uint32_t g_ovl[NACT], g_inst[NACT];
static uint8_t g_type[NACT];
static char g_name[NACT][24];
static void load_actors(const char* path) {
    FILE* f = fopen(path, "r"); char ln[256];
    if (!f) { perror(path); exit(1); }
    while (fgets(ln, sizeof ln, f)) {
        int id; unsigned o, in; char t[16], nm[64];
        if (ln[0] == '#' || sscanf(ln, "%x %x %x %15s %63s", (unsigned*)&id, &o, &in, t, nm) != 5) continue;
        g_ovl[id] = o; g_inst[id] = in; g_type[id] = t[0] == 'P' ? T_PERMANENT : t[0] == 'A' ? T_ABSOLUTE : T_NORMAL;
        snprintf(g_name[id], sizeof g_name[id], "%s", nm);
    }
    fclose(f);
}

/* ---- scene description (text; see data/scenes/ *.txt) ---- */
#define MAXROOM 16
#define MAXLIST 80
enum { F_SELFKILL = 1, F_SINGLE = 2, F_HOLD = 4, F_BREAK = 8, F_LATE = 16, F_ENEMY = 32 };
typedef struct { int16_t id; uint8_t flags; uint8_t nkid; int16_t kid; uint8_t nleak; uint16_t leak; char tag[28]; } RAct;
typedef struct { int n; RAct a[MAXLIST]; } RoomDef;
typedef struct { int16_t id; int8_t a, b; char tag[24]; } TransDef;
typedef struct { char name[64]; int nroom, ntrans; TransDef t[32]; RoomDef r[MAXROOM]; } SceneDef;
static void load_scene(SceneDef* s, const char* path) {
    FILE* f = fopen(path, "r"); char ln[256]; int room = -1;
    memset(s, 0, sizeof *s);
    if (!f) { perror(path); exit(1); }
    while (fgets(ln, sizeof ln, f)) {
        char* h = strchr(ln, '\n'); if (h) *h = 0;
        if (ln[0] == '#' || !ln[0]) continue;
        if (!strncmp(ln, "scene ", 6)) snprintf(s->name, sizeof s->name, "%s", ln + 6);
        else if (!strncmp(ln, "trans ", 6)) {
            unsigned id; int a, b; char tag[64] = "";
            if (sscanf(ln + 6, "%x %d %d %63s", &id, &a, &b, tag) < 3) { fprintf(stderr, "bad: %s\n", ln); exit(1); }
            TransDef* t = &s->t[s->ntrans++]; t->id = (int16_t)id; t->a = (int8_t)a; t->b = (int8_t)b; snprintf(t->tag, sizeof t->tag, "%s", tag);
        } else if (!strncmp(ln, "room ", 5)) { room = atoi(ln + 5); if (room + 1 > s->nroom) s->nroom = room + 1; }
        else if (!strncmp(ln, "act ", 4)) {
            unsigned id, kid = 0, nk = 0, leak = 0, nl = 0; char fl[16] = "", tag[64] = "";
            if (sscanf(ln + 4, "%x %15s %u %x %u %x %63s", &id, fl, &nk, &kid, &nl, &leak, tag) < 2) { fprintf(stderr, "bad: %s\n", ln); exit(1); }
            RAct* a = &s->r[room].a[s->r[room].n++];
            a->id = (int16_t)id; a->nkid = (uint8_t)nk; a->kid = (int16_t)kid; a->nleak = (uint8_t)nl; a->leak = (uint16_t)leak;
            snprintf(a->tag, sizeof a->tag, "%s", tag);
            for (char* c = fl; *c; c++) a->flags |= *c == 'k' ? F_SELFKILL : *c == 's' ? F_SINGLE : *c == 'h' ? F_HOLD : *c == 'b' ? F_BREAK : *c == 'l' ? F_LATE : *c == 'e' ? F_ENEMY : 0;
        }
    }
    fclose(f);
}

/* ---- world ---- */
typedef struct { uint32_t addr; int16_t id; int8_t room; uint8_t slot; uint8_t src; } Act; /* src: 0 room list,1 transition,2 temporary,3 child */
typedef struct {
    int na; Act a[MAXA];
    uint8_t cnt[NACT]; uint32_t oaddr[NACT];
    int8_t cur, prev; uint32_t trans; uint32_t absAddr;
    uint64_t gone[MAXROOM][2]; /* room-list slots that no longer load */
    uint32_t single[NACT / 32 + 1];
    uint8_t oom;
    Heap h;
} World;
static inline size_t w_size(const World* w) { return offsetof(World, h) + offsetof(Heap, nd) + sizeof(Node) * (size_t)w->h.n; }
static inline void w_copy(World* d, const World* s) { memcpy(d, s, w_size(s)); }

static inline int w_spawn(World* w, int id, int room, int slot, int src) {
    if (w->na >= MAXA) return -1;
    if (g_ovl[id] && !w->oaddr[id]) {
        uint32_t p;
        if (g_type[id] == T_ABSOLUTE) { if (!w->absAddr) w->absAddr = h_mallocR(&w->h, 0x27A0, id, K_OVL); p = w->absAddr; }
        else if (g_type[id] == T_PERMANENT) p = h_mallocR(&w->h, g_ovl[id], id, K_OVL);
        else p = h_malloc(&w->h, g_ovl[id], id, K_OVL);
        if (!p) { w->oom = 1; return -1; }
        w->oaddr[id] = p; w->cnt[id] = 0;
    }
    uint32_t p = h_malloc(&w->h, g_inst[id], id, K_INST);
    if (!p) {
        w->oom = 1;
        if (g_ovl[id] && !w->cnt[id] && g_type[id] == T_NORMAL) { h_free(&w->h, w->oaddr[id]); w->oaddr[id] = 0; }
        return -1;
    }
    w->cnt[id]++;
    w->a[w->na] = (Act){ p, (int16_t)id, (int8_t)room, (uint8_t)slot, (uint8_t)src };
    return w->na++;
}
static inline void w_delete(World* w, int i) {
    int id = w->a[i].id;
    h_free(&w->h, w->a[i].addr);
    w->cnt[id]--;
    if (!w->cnt[id] && w->oaddr[id]) {
        if (g_type[id] == T_NORMAL) { h_free(&w->h, w->oaddr[id]); w->oaddr[id] = 0; }
        else if (g_type[id] == T_ABSOLUTE) w->oaddr[id] = 0;
    }
    memmove(&w->a[i], &w->a[i + 1], sizeof(Act) * (size_t)(w->na - i - 1));
    w->na--;
}
static inline void w_transitions(World* w, const SceneDef* s) { /* Actor_SpawnTransitionActors */
    for (int i = 0; i < s->ntrans; i++) {
        if (w->trans >> i & 1) continue;
        int a = s->t[i].a, b = s->t[i].b;
        if ((a >= 0 && (a == w->cur || a == w->prev)) || (b >= 0 && (b == w->cur || b == w->prev)))
            if (w_spawn(w, s->t[i].id, w->cur, i, 1) >= 0) w->trans |= 1u << i;
    }
}
static inline int isgone(const World* w, int r, int slot) { return (int)(w->gone[r][slot >> 6] >> (slot & 63) & 1); }
static inline void setgone(World* w, int r, int slot) { w->gone[r][slot >> 6] |= 1ull << (slot & 63); }
/* Actor_SpawnSetupActors for the current room, then the init/update passes that follow in the same frame */
/* `initial`: first room of a scene. Graphics objects are still loading, so inits run after every actor has been spawned
 * (children and init-time allocations come last). On a room change the community tables have them happen in place. */
static inline void w_setup(World* w, const SceneDef* s, int spawners, int initial) {
    const RoomDef* r = &s->r[w->cur];
    int kill[MAXLIST], nk = 0; uint32_t killaddr[MAXLIST];
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < r->n; i++) {
            const RAct* a = &r->a[i];
            if ((initial && (a->flags & F_LATE)) != pass) continue;
            int dead = isgone(w, w->cur, i) || (a->flags & F_SELFKILL);
            if (a->flags & F_SINGLE) {
                if (w->single[a->id >> 5] >> (a->id & 31) & 1) dead = 1;
                else w->single[a->id >> 5] |= 1u << (a->id & 31);
            }
            if (dead && (a->flags & F_ENEMY)) continue; /* room-clear flag: Actor_Spawn refuses, overlay loaded and freed again */
            int k = w_spawn(w, a->id, (a->flags & F_SINGLE) && !dead ? -1 : w->cur, i, 0);
            if (k < 0) continue;
            if (!initial) for (int j = 0; j < a->nleak; j++) h_malloc(&w->h, a->leak, a->id, K_LEAK);
            if (dead) { killaddr[nk] = w->a[k].addr; kill[nk++] = i; }
        }
    if (initial) for (int i = 0; i < r->n; i++)
        for (int j = 0; j < r->a[i].nleak; j++) h_malloc(&w->h, r->a[i].leak, r->a[i].id, K_LEAK);
    for (int i = 0; i < nk; i++)
        for (int k = 0; k < w->na; k++) if (w->a[k].addr == killaddr[i]) { w_delete(w, k); break; }
    if (spawners)
        for (int i = 0; i < r->n; i++)
            if (r->a[i].nkid && !isgone(w, w->cur, i))
                for (int j = 0; j < r->a[i].nkid; j++) w_spawn(w, r->a[i].kid, w->cur, i, 3);
}
static inline void w_enter(World* w, const SceneDef* s, int room, uint32_t hdr, int spawners) { /* scene start */
    memset(w, 0, offsetof(World, h)); h_init(&w->h, 0, ARENA_SIZE, hdr);
    h_malloc(&w->h, 0xD80, 0, K_INST); h_malloc(&w->h, 0x2000, 0, K_OTHER); h_malloc(&w->h, 0x3800, 0, K_OTHER);
    w->cur = (int8_t)room; w->prev = -1;
    w_transitions(w, s); w_setup(w, s, spawners, 1);
}
enum { RC_DRAWN = 1, RC_SPAWN_EARLY = 2, RC_SPAWN_LATE = 4 };
/* Room_RequestNewRoom .. Room_ProcessRoomRequest .. Room_FinishRoomChange through transition actor `plane`.
 * RC_DRAWN: old-room actors were on screen, so they are freed only after the shared planes were re-created. */
static inline void w_change(World* w, const SceneDef* s, int room, int plane, int flags) {
    int old = w->cur;
    w->prev = (int8_t)old; w->cur = (int8_t)room;
    w_transitions(w, s);
    w_setup(w, s, flags & RC_SPAWN_EARLY, 0);
    for (int k = 0; k < w->na; k++) if (w->a[k].src == 1 && w->a[k].slot == plane) w->a[k].room = (int8_t)room;
    w->prev = -1;
    uint32_t del[MAXA]; int nd = 0;
    for (int k = 0; k < w->na; k++) if (w->a[k].room >= 0 && w->a[k].room != room) {
        del[nd++] = w->a[k].addr;
        if (w->a[k].src == 1) w->trans &= ~(1u << w->a[k].slot);
    }
    if (flags & RC_DRAWN) w_transitions(w, s);
    for (int i = 0; i < nd; i++) for (int k = 0; k < w->na; k++) if (w->a[k].addr == del[i]) { w_delete(w, k); break; }
    if (!(flags & RC_DRAWN)) w_transitions(w, s);
    if (flags & RC_SPAWN_LATE) {
        const RoomDef* r = &s->r[room];
        for (int i = 0; i < r->n; i++) if (r->a[i].nkid && !isgone(w, room, i))
            for (int j = 0; j < r->a[i].nkid; j++) w_spawn(w, r->a[i].kid, room, i, 3);
    }
}
/* oldest live bomb explodes: En_Clear_Tag is spawned while the bomb still exists, then the bomb is deleted */
static inline void w_explode(World* w) {
    int b = -1; for (int k = 0; k < w->na; k++) if (w->a[k].id == 0x9 && w->a[k].src == 2) { b = k; break; }
    if (b < 0) return;
    uint32_t a = w->a[b].addr; w_spawn(w, 0xA2, w->cur, 0, 2);
    for (int k = 0; k < w->na; k++) if (w->a[k].addr == a) { w_delete(w, k); break; }
}
static void w_print(const World* w, FILE* f) {
    for (int i = 0; i < w->h.n; i++) {
        const Node* n = &w->h.nd[i];
        const Act* a = NULL;
        if (n->kind == K_INST) for (int k = 0; k < w->na; k++) if (w->a[k].addr == n->addr + w->h.hdr) a = &w->a[k];
        if (n->isFree) fprintf(f, "%06X %05X free\n", n->addr + w->h.hdr, n->size);
        else fprintf(f, "%06X %05X %s %03X %s%s", n->addr + w->h.hdr, n->size, n->kind == K_OVL ? "OVL " : n->kind == K_LEAK ? "LEAK" : "INST", n->id & 0xFFF, n->id >= 0 ? g_name[n->id] : "", a ? "" : "\n");
        if (a) fprintf(f, " room %d slot %d\n", a->room, a->slot);
    }
}
#endif
