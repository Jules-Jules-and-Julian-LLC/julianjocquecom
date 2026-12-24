// Drives the public simulator Project Oceanside (built separately from its own repository) through the same
// random room changes as compare_oceanside.c and prints every address. Not needed to run the search.
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include "Constants.h"
#include "Heap.h"
#include "Scene.h"
static unsigned long long S; static unsigned rnd() { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return (unsigned)(S >> 16); }
int main(int argc, char** argv) {
    std::cout.setstate(std::ios_base::failbit);
    Scene* sc = new Scene(MM_US, argv[1]); int seqs = atoi(argv[2]), start = atoi(argv[3]);
    for (int q = 0; q < seqs; q++) {
        Heap* h = new Heap(sc, MM_US0_START, MM_US0_LINK_SIZE); S = 0x9E3779B97F4A7C15ull * (q + 1);
        h->LoadInitialRoom(start);
        int steps = 1 + rnd() % 6;
        for (int i = 0; i < steps; i++) {
            int cur = h->GetCurrentRoomNumber(), nt = 0, c[16];
            for (auto& t : sc->GetTransitionActors()) { auto r = t.second->GetRoomsConnectedByTransition(); if (r.first == cur || r.second == cur) c[nt++] = t.first; }
            int nb = rnd() % 4; for (int b = 0; b < nb; b++) h->AllocateTemporaryActor(0x0009);
            if (rnd() % 2) h->AllocateTemporaryActor(0x00A2);
            int pl = c[rnd() % nt]; auto r = sc->GetTransitionActors()[pl]->GetRoomsConnectedByTransition();
            h->ChangeRoom(r.first == cur ? r.second : r.first, pl, nullptr, rnd() % 2);
        }
        printf("seq %d\n", q);
        for (Node* n = h->GetHead()->GetNext(); n && n != h->GetTail(); n = n->GetNext())
            if (n->GetType() != 'L') printf("%06X %03X %c\n", n->GetAddress() - MM_US0_START, n->GetID(), n->GetType());
        h->ResetHeap();
    }
}
