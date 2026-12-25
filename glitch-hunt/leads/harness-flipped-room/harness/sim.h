/* Sandbox core API. Game code above this line is real; everything declared here is harness. */
#ifndef SIM_H
#define SIM_H
#define SIM_ARENA_SIZE 0x100000
#define SIM_ZHEAP_SIZE 0xA0000
typedef struct Sim { short camYaw; int damage; int frame; } Sim;
extern Sim gSim;
void Sim_Fatal(const char* m);
void Sim_SyntheticRoot(unsigned off, short* d);

#ifdef GLOBAL_H   /* game-side users only */
#define SIM_MAXV 512
#define SIM_MAXP 512
typedef struct Mesh {
    Vec3s v[SIM_MAXV]; CollisionPoly p[SIM_MAXP]; SurfaceType s[8]; WaterBox w[4]; CollisionHeader h;
    int nv, np, ns, nw;
} Mesh;
void Mesh_Clear(Mesh* m);
int  Mesh_Vtx(Mesh* m, double x, double y, double z);
int  Mesh_Tri(Mesh* m, int a, int b, int c, int type);
void Mesh_Quad(Mesh* m, const double* a, const double* b, const double* c, const double* d, int type);
void Mesh_Water(Mesh* m, double x, double z, double w, double l, double y);
void Mesh_Finish(Mesh* m);

typedef struct Pad { signed char x, y; unsigned short btn; } Pad;   /* raw stick -128..127, N64 button bits */
extern PlayState gPlay;
extern Player* gP;
extern u8 gZeldaHeap[];
void Glue_InitActors(void); void Glue_SetCategory(s32 id, s32 cat); const char* Glue_ActorName(s32 id); u32 Glue_InstSize(s32 id); u32 Glue_OvlSize(s32 id);
extern s32 gGlueOverlays;
void Sim_DrawPass(void);
void Sim_LoadScene(Mesh* m);
Player* Sim_Spawn(int form, float x, float y, float z, int yaw);
void Sim_Step(Pad pad);
void Sim_Save(int slot);
void Sim_Load(int slot);
const char* Sim_ActionName(void);
const char* Sim_FnName(void* fn);
#endif
#endif
