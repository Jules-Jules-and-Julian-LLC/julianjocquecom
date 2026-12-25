/* Harness API. Nothing in this folder is game code; the game's own files are compiled from the decomp by build.sh. */
#ifndef SIM_H
#define SIM_H
#define SIM_ARENA_ADDR 0x80800000u   /* scene, room buffer and object buffer */
#define SIM_ARENA_SIZE 0x01000000u
#define SIM_ZHEAP_ADDR 0x80400000u   /* the actor heap */
typedef struct Sim { short camYaw; int frame; } Sim;
extern Sim gSim;
void Sim_Fatal(const char* m);
#ifdef GLOBAL_H
extern u8* gArena; extern u32 gArenaPos;
s32 Cart_Read(DmaRequest* req, void* ram, uintptr_t vrom, size_t size, OSMesgQueue* q);
void Glue_InitActors(void); const char* Glue_ActorName(s32 id); void Glue_SetDummy(s32 id, s32 cat, s32 objectId);
#endif
#endif
