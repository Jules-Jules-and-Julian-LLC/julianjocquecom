/* Model of one Clock Town guard against Deku Link (own code; rules re-written from the decompilation).
 * Guard at (0,0) facing +z, gate behind him (z<0). He slides on x only.  Rules modelled:
 *   z_en_stop_heishi.c:231-286 slide target, clamp unk_288, step ramp; :200-217 reset beyond 240 units
 *   z_collision_check.c SetOCvsOC: the guard is immovable, so Link takes the whole overlap
 *   Link: radius 12, guard radius 50, Deku top speed 6.0, times 1.5 per 20 fps frame = 9.0 units
 * Not modelled: walls other than the gate edges, acceleration, turning, camera, scene geometry.
 * Search: beam over 16 stick directions + stand still, so the result is optimistic for Link. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
typedef struct { float x,z,g,m; float px,pz; } S;
static float approach(float v,float t,float f,float s){ if(v!=t){ float d=(t-v)*f; if(d>s)d=s; if(d<-s)d=-s; v+=d;} return v; }
static float SP=9.0f, CL=50, W=200;
static void step(S*s,int a){
    /* collision pass uses last frame's positions */
    float dx=s->x-s->g,dz=s->z,d=sqrtf(dx*dx+dz*dz),o=62-d; float ox=0,oz=0;
    if(o>0){ if(d<0.008f){ox=o;}else{ox=dx*o/d;oz=dz*o/d;} }
    float vx=0,vz=0; if(a<16){ float t=a*(float)M_PI/8; vx=SP*sinf(t); vz=SP*cosf(t);}    
    float nx=s->x+vx+ox,nz=s->z+vz+oz;
    /* gate: solid outside |x|>W-12 for z<=12 */
    if(nz<12 && fabsf(nx)>W-12){ if(s->z>=12) nz=12; else nx=(nx>0?1:-1)*(W-12); }
    s->x=nx; s->z=nz;
    /* guard (NPC) updates after Link */
    if(sqrtf(nx*nx+nz*nz)<240){ float t=nx; if(t>CL)t=CL; if(t<-CL)t=-CL; s->g=approach(s->g,t,0.5f,s->m); s->m=approach(s->m,50,0.3f,1.0f);} 
    else { s->m=0; if(fabsf(s->g)>3) s->g=approach(s->g,0,0.3f,5.0f); }
}
static int cmp(const void*a,const void*b){ float p=((S*)a)->px,q=((S*)b)->px; return p<q?-1:p>q; }
/* returns frames needed to get 62+ behind him, or -1 */
static int search(S*st,int n,int maxf){
    enum{B=500}; static S cur[B],nxt[B*17]; int nc=n; memcpy(cur,st,n*sizeof(S));
    for(int f=1;f<=maxf;f++){ int k=0;
        for(int i=0;i<nc;i++)for(int a=0;a<17;a++){ S s=cur[i]; step(&s,a); if(s.z<-62) return f;
            /* score: low z plus how open the side is */
            float open=fabsf(s.x-s.g); s.px=s.z-0.7f*(open>90?90:open)+0.2f*s.m; nxt[k++]=s; }
        qsort(nxt,k,sizeof(S),cmp); int m=0; /* keep spread: skip near duplicates */
        for(int i=0;i<k&&m<B;i++){ int dup=0; for(int j=m-1;j>=0&&j>m-12;j--) if(fabsf(cur[j].x-nxt[i].x)<1&&fabsf(cur[j].z-nxt[i].z)<1&&fabsf(cur[j].g-nxt[i].g)<1&&fabsf(cur[j].m-nxt[i].m)<.5f){dup=1;break;} if(!dup)cur[m++]=nxt[i]; }
        nc=m; }
    return -1; }
int main(void){
    float cl[]={50,90,130}; int c,i; setvbuf(stdout,NULL,_IOLBF,0);
    puts("A. running in from outside the 240 circle (guard at home, step 0)");
    for(c=0;c<3;c++){ CL=cl[c]; float lo=62,hi=400; for(i=0;i<6;i++){ W=(lo+hi)/2; S st[33]; int n=0; for(int k=-16;k<=16;k++){ float t=k*(float)M_PI/34; S s={245*sinf(t),245*cosf(t),0,0,0,0}; if(s.z<14||fabsf(s.x)>W+150)continue; st[n++]=s;} if(search(st,n,60)>=0)hi=W;else lo=W; }
        printf("   clamp %3.0f: smallest gate half-width that can be beaten ~ %.0f (static cover %.0f)\n",CL,hi,CL+62+12); }
    puts("B. scene reload with Link already beside him: frames of head start he can have");
    for(c=0;c<3;c++) for(int side=62;side<=110;side+=16){ CL=cl[c]; W=CL+74-6; /* gate he fully covers when settled */ if(side>W-12)continue; int best=-1; for(int h=0;h<30;h++){ S s={side,14,0,0,0,0}; for(int k=0;k<h;k++) step(&s,16); if(search(&s,1,60)>=0) best=h; else break; }
        printf("   clamp %3.0f gate half-width %3.0f, Link %3d to the side: passes with head start up to %d frames\n",CL,W,side,best); }
    return 0; }
