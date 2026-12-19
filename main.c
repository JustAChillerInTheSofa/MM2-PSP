// Kublox 0.6 for PSP. English UI, embedded fonts and graphics.
// Cross: play or confirm. Circle: action or back. Square: inventory.
// Triangle: Clothes. Left and right: orbit or browse. START: save and exit.
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>

PSP_MODULE_INFO("Kublox",0,0,6);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define RGB(r,g,b) (0xff000000u | ((b)<<16) | ((g)<<8) | (r))
#define LOBBY_TIME 15.0f
#define ROUND_TIME 90.0f
#define RESULT_TIME 6.0f
#define SHOW_TIME 3.5f
#define PLAYER_SPEED 4.35f
#define PEOPLE 6
#define SKINS 5
#define COIN_N 8
#define COIN_LIMIT 999999
#define UI_CAP 6144
#define PI_F 3.14159265f

static unsigned int list[262144] __attribute__((aligned(16)));
typedef struct { unsigned int c; float x,y,z; } V;
typedef struct { float x,z; } Pos;
typedef struct { float x,z,a; unsigned int shirt; } Person;
typedef struct {
    Person p;
    int role,active,moving;
    float phase,think;
    Pos goal;
} Agent;
enum { MENU, LOBBY, REVEAL, PLAY, RESULTS };
enum { CIVIL, SHERIFF, SHADOW };
enum { NONE, WARDROBE, SHOP };
enum { CAUGHT, TIMEOUT, LAST_ONE };
static const char *roleName[] = {"Innocent","Sheriff","Murderer"};
static const unsigned roleColor[]={RGB(95,245,180),RGB(96,199,255),RGB(255,107,123)};
typedef struct { const char *name; int price; unsigned int base, stripe; } Outfit;
static const Outfit outfit[SKINS]={
    {"Classic", 0,RGB(35,100,220),RGB(229,243,255)},
    {"Surf",  8,RGB(13,158,177),RGB(123,255,226)},
    {"Sunset",  15,RGB(224,76,61),RGB(255,187,83)},
    {"Cosmos", 25,RGB(114,62,204),RGB(245,153,255)},
    {"Crown", 40,RGB(43,47,72),RGB(255,212,72)}
};
static Agent unit[PEOPLE];
static Pos token[COIN_N];
static float respawn[COIN_N];
static int state,page,cursor,ask,coins,worn,earned,bonus,finishReason;
static int shadow,sheriff,viewer,charge,deals,rounds[3],restoreWarn;
static unsigned int owned=1, rng=1;
static float camera,clockTime,timer,tagCd,signalTime,signalAge,aiDelay;
static float noticeTime,openedTime,saveFlash,exitWarn;
static float retryIn;
static const char *notice="";
static void notify(const char *s) { notice=s; noticeTime=1.65f; }
static float down(float t,float dt) { return fmaxf(0,t-dt); }
static int pick(int n){
    rng ^= rng<<13; rng ^= rng>>17; rng ^= rng<<5;
    return (int)(rng % (unsigned)n);
}
static Pos pos(int i){ return (Pos){unit[i].p.x,unit[i].p.z}; }
static float dist2(Pos a, Pos b){
    float x=a.x-b.x,z=a.z-b.z;
    return x*x+z*z;
}

// Alternate between two verified save slots. Keep the existing 0.5 filenames.
typedef struct { uint32_t magic,seq,balance,items,skin,check; } Record;
static char paths[2][512];
static int current=-1, dirty, saveError;
static uint32_t sequence;
static uint32_t checksum(const Record *r){
    uint32_t v[5]={r->magic,r->seq,r->balance,r->items,r->skin};
    uint32_t h=2166136261u;
    for(int i=0;i<5;i++) h=(h^v[i])*16777619u;
    return h;
}
static int readRecord(int slot,Record *r){
    FILE *fp=fopen(paths[slot],"rb");
    if(!fp) return errno==ENOENT ? 0 : -1;
    int ok=fread(r,sizeof *r,1,fp)==1;
    fclose(fp);
    if(!ok || r->magic!=0x54524335u || r->check!=checksum(r) ||
       r->balance>COIN_LIMIT || r->skin>=SKINS || !(r->items&1u) ||
       r->items>=(1u<<SKINS) || !(r->items&(1u<<r->skin))) return -1;
    return 1;
}
static void loadProfile(const char *boot){
    if(!boot) boot="";
    const char *slash=strrchr(boot,'/');
    int n=slash ? (int)(slash-boot+1) : 0;
    if(n>490) n=0;
    Record data[2]={{0}};
    int status[2];
    current=-1; sequence=0; dirty=saveError=restoreWarn=0;
    coins=worn=0; owned=1;
    for(int i=0;i<2;i++){
        snprintf(paths[i],sizeof paths[i],"%.*strace%d.sav",n,boot,i);
        status[i]=readRecord(i,&data[i]);
        if(status[i]==1 && (current<0 || (int32_t)(data[i].seq-sequence)>0)){
            current=i;
            sequence=data[i].seq;
        }
    }
    if(current>=0){
        coins=(int)data[current].balance;
        worn=(int)data[current].skin;
        owned=data[current].items;
        restoreWarn=status[1-current]<0;
    } else if(status[0]<0 || status[1]<0) restoreWarn=2;
}
static int saveProfile(void){
    if(!dirty) return 1;
    int slot=current==0 ? 1 : 0;
    Record r={0x54524335u,sequence+1,(uint32_t)coins,owned,(uint32_t)worn,0};
    r.check=checksum(&r);
    FILE *fp=fopen(paths[slot],"wb");
    int ok=0;
    if(fp){
        ok=fwrite(&r,sizeof r,1,fp)==1;
        if(fflush(fp)!=0) ok=0;
        if(fclose(fp)!=0) ok=0;
    }
    Record test={0};
    if(!ok || readRecord(slot,&test)!=1 || test.seq!=r.seq || test.check!=r.check){
        saveError=1;retryIn=3.0f;
        return 0;
    }
    sequence=r.seq; current=slot; dirty=saveError=restoreWarn=0;
    saveFlash=1.0f;
    return 1;
}
static void award(int amount){
    if(amount<=0) return;
    if(amount>COIN_LIMIT-coins) amount=COIN_LIMIT-coins;
    coins+=amount;
    earned+=amount;
    dirty=1;
}

unsigned int shade(unsigned int c, float k) {
    return RGB((int)((c&255)*k), (int)(((c>>8)&255)*k), (int)(((c>>16)&255)*k));
}

void cube(float x, float y, float z, float w, float h, float d, unsigned int c) {
    float a=x-w/2, b=x+w/2, l=y-h/2, t=y+h/2, f=z-d/2, g=z+d/2;
    float p[8][3]={{a, l, f}, {b, l, f}, {b, t, f}, {a, t, f}, {a, l, g}, {b, l, g}, {b, t, g}, {a, t, g} };
    static const int idx[]={0, 1, 2, 0, 2, 3, 5, 4, 7, 5, 7, 6, 4, 0, 3, 4, 3, 7, 1, 5, 6, 1, 6, 2, 3, 2, 6, 3, 6, 7, 4, 5, 1, 4, 1, 0};
    static const float light[]={.8f, .95f, .65f, .85f, 1, .5f};
    V *v=sceGuGetMemory(sizeof(V)*36);
    for (int i=0;i<36;i++) {
        int j=idx[i];
        v[i]=(V){shade(c, light[i/6]), p[j][0], p[j][1], p[j][2]};
    }
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D, 36, 0, v);
}

void limb(float x, float y, float w, float h, float d, float a, unsigned int c) {
    sceGumPushMatrix();
    ScePspFVector3 p={x, y, 0};
    sceGumTranslate(&p);
    sceGumRotateX(a);
    cube(0, -h/2, 0, w, h, d, c);
    sceGumPopMatrix();
}

void person(Person p, float phase, float moving) {
    sceGumPushMatrix();
    ScePspFVector3 pos={p.x, 0, p.z};
    sceGumTranslate(&pos);
    sceGumRotateY(p.a);
    unsigned int skin=RGB(245, 200, 155), pants=RGB(40, 55, 75);
    float s=sinf(phase)*.55f*moving;
    cube(0, 1.92f, 0, .58f, .58f, .58f, skin);
    cube(-.12f, 1.98f, .296f, .065f, .085f, .015f, RGB(20, 20, 20));
    cube(.12f, 1.98f, .296f, .065f, .085f, .015f, RGB(20, 20, 20));
    cube(0, 1.79f, .296f, .19f, .035f, .015f, RGB(65, 35, 25));
    cube(0, 1.22f, 0, .72f, .8f, .4f, p.shirt);
    cube(0, 1.35f, .205f, .22f, .25f, .015f, RGB(240, 240, 240));
    limb(-.51f, 1.6f, .27f, .78f, .3f, s, skin);
    limb(.51f, 1.6f, .27f, .78f, .3f, -s, skin);
    limb(-.18f, .82f, .33f, .82f, .35f, -s, pants);
    limb(.18f, .82f, .33f, .82f, .35f, s, pants);
    sceGumPopMatrix();
}

void tree(float x, float z) {
    cube(x, 1.2f, z, .5f, 2.4f, .5f, RGB(100, 65, 35));
    cube(x, 2.7f, z, 2.1f, 1.5f, 2.1f, RGB(45, 130, 45));
    cube(x, 3.6f, z, 1.5f, .8f, 1.5f, RGB(65, 160, 55));
}

void bench(float x, float z) {
    cube(x, .55f, z, 2, .15f, .65f, RGB(130, 80, 40));
    cube(x, 1.05f, z-.3f, 2, .65f, .12f, RGB(130, 80, 40));
    cube(x-.7f, .25f, z, .15f, .5f, .5f, RGB(60, 60, 60));
    cube(x+.7f, .25f, z, .15f, .5f, .5f, RGB(60, 60, 60));
}

void house(float x, float z) {
    cube(x, 1.7f, z, 4, 3.4f, 3, RGB(145, 100, 60));
    cube(x, 3.5f, z, 4.4f, .35f, 3.4f, RGB(80, 45, 30));
    cube(x, 3.8f, z, 3.5f, .3f, 2.7f, RGB(100, 55, 35));
    cube(x, 4.1f, z, 2.5f, .3f, 2, RGB(100, 55, 35));
    cube(x, .95f, z+1.52f, .9f, 1.9f, .1f, RGB(65, 40, 25));
    for (int i=-1;i<=1;i+=2) {
        cube(x+i*1.2f, 2, z+1.53f, .8f, .8f, .08f, RGB(120, 195, 230));
    }
    for (int i=0;i<8;i++) {
        cube(x, .2f+i*.4f, z+1.51f, 4, .025f, .03f, RGB(95, 65, 40));
    }
}

void fountain(void) {
    cube(0, .15f, 0, 3.6f, .3f, 3.6f, RGB(170, 170, 170));
    cube(0, .32f, 0, 3.2f, .1f, 3.2f, RGB(40, 160, 220));
    for (int i=-1;i<=1;i+=2) {
        cube(0, .45f, i*1.7f, 3.6f, .6f, .25f, RGB(190, 190, 190));
        cube(i*1.7f, .45f, 0, .25f, .6f, 3.6f, RGB(190, 190, 190));
    }
    cube(0, .9f, 0, .5f, 1.6f, .5f, RGB(200, 200, 200));
    cube(0, 1.65f, 0, 1.4f, .2f, 1.4f, RGB(180, 180, 180));
    for (int i=0;i<16;i++) {
        float a=i*.3927f, t=fmodf(clockTime+i*.06f, 1);
        cube(cosf(a)*t, 1.8f+1.5f*t-2.3f*t*t, sinf(a)*t, .07f, .16f, .07f, RGB(100, 210, 255));
    }
}

void floorTiles(int size, unsigned int color) {
    for (int x=-size;x<size;x+=2) {
        for (int z=-size;z<size;z+=2) {
            cube(x+1.0f, -0.15f, z+1.0f, 2, 0.3f, 2, color);
        }
    }
}

void lobby(void) {
    floorTiles(14, RGB(75, 145, 60));
    for (int i=-10;i<10;i+=2) {
        cube(i+1.0f, 0.025f, 0, 2, 0.05f, 4, RGB(175, 175, 170));
        if(i < -2 || i >= 2) {
            cube(0, 0.025f, i+1.0f, 4, 0.05f, 2, RGB(175, 175, 170));
        }
    }
    fountain();
    house(-6, -8);
    house(6, -8);
    house(-6, 8);
    tree(-9, -5);
    tree(9, -5);
    tree(-9, 5);
    tree(9, 5);
    bench(-5, 3);
    bench(5, 3);
    for (int i=-10;i<=10;i+=2) {
        cube(i, .8f, -11, .2f, 1.6f, .2f, RGB(115, 75, 40));
        cube(i, .8f, 11, .2f, 1.6f, .2f, RGB(115, 75, 40));
    }
    cube(0, .8f, -11, 21, .15f, .15f, RGB(115, 75, 40));
    cube(0, .8f, 11, 21, .15f, .15f, RGB(115, 75, 40));
}

// Use the same map geometry for rendering,
// collision detection and pathfinding.
typedef struct { float x,z,hw,hd; } Block;
static const Block desks[]={
    {-4,-4,2.1f,.83f},{4,-4,2.1f,.83f},
    {-4,4,2.1f,.83f},{4,4,2.1f,.83f},
    {-6.5f,0,.68f,1.36f},{6.5f,0,.68f,1.36f}
};
static const Block yard[]={
    {0,0,1.82f,1.82f},{-6,-8,2,1.6f},{6,-8,2,1.6f},{-6,8,2,1.6f},
    {-9,-5,.32f,.32f},{9,-5,.32f,.32f},{-9,5,.32f,.32f},{9,5,.32f,.32f},
    {-5,3,1,.37f},{5,3,1,.37f}
};
#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
static int officeMap(void){return state==PLAY || state==REVEAL || state==RESULTS;}
static int blocked(Pos p){
    if(fabsf(p.x)>9 || fabsf(p.z)>9) return 1;
    int inside=officeMap();
    const Block *b=inside ? desks : yard;
    for(int i=0;i<(inside ? COUNT(desks) : COUNT(yard));i++)
        if(fabsf(p.x-b[i].x)<b[i].hw+.38f && fabsf(p.z-b[i].z)<b[i].hd+.38f)
            return 1;
    return 0;
}
static int openLine(Pos p,Pos q){
    float dx=q.x-p.x,dz=q.z-p.z;
    int n=(int)(fmaxf(fabsf(dx),fabsf(dz))*4)+1;
    for(int i=1;i<n;i++){
        float t=(float)i/n;
        if(blocked((Pos){p.x+t*dx,p.z+t*dz})) return 0;
    }
    return 1;
}
static Pos roam(void){
    for(int k=0;k<50;k++){
        Pos x={(float)(pick(17)-8),(float)(pick(17)-8)};
        if(!blocked(x)) return x;
    }
    return (Pos){0,6};
}
static int stepActor(int i,float dx,float dz){
    Agent *u=&unit[i];
    Pos q=pos(i);
    if(!blocked((Pos){q.x+dx,q.z})) u->p.x+=dx;
    if(!blocked((Pos){u->p.x,q.z+dz})) u->p.z+=dz;
    dx=u->p.x-q.x; dz=u->p.z-q.z;
    float s=sqrtf(dx*dx+dz*dz);
    u->moving=s>.0001f;
    if(u->moving){u->phase+=s*2.6f;u->p.a=atan2f(dx,dz);}
    return u->moving;
}

// Route bots around desks and the fountain using a 19x19 grid.
#define GRID 19
static Pos cellPos(int a) {return (Pos){a%GRID-9,a/GRID-9};}
static int nearCell(Pos a){
    int x=(int)floorf(a.x+9.5f),z=(int)floorf(a.z+9.5f);
    int best=-1;
    float score=1e6f;
    for(int i=x-1;i<=x+1;i++) for(int j=z-1;j<=z+1;j++){
        if(i<0 || j<0 || i>=GRID || j>=GRID) continue;
        int c=j*GRID+i;
        Pos p=cellPos(c);
        float d=dist2(a,p);
        if(d<score && !blocked(p) && openLine(a,p)){best=c;score=d;}
    }
    return best;
}
static Pos route(Pos a,Pos b){
    if(openLine(a,b)) return b;
    int first=nearCell(a),last=nearCell(b);
    if(first<0 || last<0) return a;
    static int prev[GRID*GRID],q[GRID*GRID];
    for(int i=0;i<GRID*GRID;i++) prev[i]=-1;
    int h=0,t=1;
    prev[first]=first; q[0]=first;
    while(h<t && prev[last]<0){
        int c=q[h++], adj[]={c-1,c+1,c-GRID,c+GRID};
        for(int j=0;j<4;j++){
            int d=adj[j];
            if(d<0 || d>=GRID*GRID || prev[d]!=-1) continue;
            if(dist2(cellPos(d),cellPos(c))>1.1f || blocked(cellPos(d))) continue;
            prev[d]=c; q[t++]=d;
        }
    }
    if(prev[last]<0) return a;
    while(last!=first && !openLine(a,cellPos(last))) last=prev[last];
    return cellPos(last);
}

static Pos badgeSpot,way[PEOPLE];
static int badgeDown;
static float badgeWait,nav[PEOPLE];
static const Pos spawn[PEOPLE]={{0,7},{-7,-7},{7,-7},{-8,3},{8,3},{0,-3}};
static void resetPeople(void){
    static const Pos yardSpawn[6]={{0,5},{-3,-4},{3,-4},{-6,1},{6,1},{0,-6}};
    const Pos *start=officeMap()?spawn:yardSpawn;
    const unsigned clothes[PEOPLE]={0,RGB(231,77,99),RGB(72,190,120),
        RGB(159,95,231),RGB(246,155,47),RGB(235,236,217)};
    for(int i=0;i<PEOPLE;i++){
        unit[i]=(Agent){0};
        unit[i].active=1;
        unit[i].p=(Person){start[i].x,start[i].z,PI_F,
                           i ? clothes[i] : outfit[worn].base};
        if(blocked(pos(i))){unit[i].p.x=0;unit[i].p.z=5;}
        unit[i].goal=roam();nav[i]=0;
    }
    camera=0;viewer=0;
}
static void enterLobby(void){
    state=LOBBY;timer=LOBBY_TIME;page=NONE;
    resetPeople();
    unit[0].p.z=5;
    noticeTime=signalTime=0;badgeDown=0;
}
static void beginDeal(void){
    if(!deals){
        for(int i=0;i<3;i++) rounds[i]=i;
        for(int i=2;i>0;i--){
            int k=pick(i+1),tmp=rounds[k]; rounds[k]=rounds[i]; rounds[i]=tmp;
        }
        deals=3;
    }
    state=REVEAL;timer=SHOW_TIME;page=NONE;
    resetPeople();
    int role=rounds[--deals];
    shadow=role==SHADOW ? 0 : 1+pick(PEOPLE-1);
    do sheriff=role==SHERIFF ? 0 : 1+pick(PEOPLE-1); while(sheriff==shadow);
    unit[shadow].role=SHADOW; unit[sheriff].role=SHERIFF;
    earned=bonus=charge=0;
    badgeDown=0;
    signalAge=signalTime=noticeTime=0;
    tagCd=shadow==0?1.0f:7.0f; aiDelay=1.2f;
    for(int i=0;i<COIN_N;i++){
        for(int n=0;n<50;n++){
            token[i]=roam();
            int valid=dist2(token[i],pos(0))>3;
            for(int j=0;j<i;j++) if(dist2(token[i],token[j])<6) valid=0;
            if(valid) break;
        }
        respawn[i]=0;
    }
}
static int survivors(void){
    int n=0;
    for(int i=0;i<PEOPLE;i++) n+=unit[i].active;
    return n;
}
static int myWin(void){return (finishReason==LAST_ONE)==(unit[0].role==SHADOW);}
static void endRound(int reason){
    state=RESULTS;timer=RESULT_TIME;finishReason=reason;
    noticeTime=0;page=NONE;
    bonus=myWin()?5:1;
    if(bonus>COIN_LIMIT-coins) bonus=COIN_LIMIT-coins;
    award(bonus);
}
static void revealTrail(int seconds){
    signalTime=(float)seconds;
    signalAge=0;
    aiDelay=(shadow==0?2.8f:2.2f)+pick(55)*.01f;
    for(int i=1;i<PEOPLE;i++) unit[i].think=nav[i]=0;
}
static int nearestTarget(int i,float reach){
    int result=-1;
    float best=reach*reach;
    for(int j=0;j<PEOPLE;j++){
        if(j==i || !unit[j].active) continue;
        float d=dist2(pos(i),pos(j));
        if(d<best && openLine(pos(i),pos(j))){result=j;best=d;}
    }
    return result;
}
static void tag(int j){
    if(j<0 || j==shadow || !unit[j].active || tagCd>0) return;
    unit[j].active=0;unit[j].moving=0;
    if(j==sheriff){
        badgeSpot=pos(j);badgeDown=1;badgeWait=1.5f;sheriff=-1;
    }
    if(j==0) viewer=shadow;
    tagCd=shadow==0?5.5f:8.0f;revealTrail(4);
    if(survivors()==1){endRound(LAST_ONE);return;}
    if(j==0) notify("You're out");
    else if(badgeDown) notify("Badge dropped");
    else if(shadow==0) notify("You're on the map");
    else notify("Red trail spotted");
}
static int canCatch(void){
    if(sheriff<0 || signalTime<=0) return 0;
    float reach=sheriff==0 ? 5.0f : (shadow==0?1.5f:2.0f);
    return dist2(pos(sheriff),pos(shadow))<=reach*reach &&
           openLine(pos(sheriff),pos(shadow));
}
static void takeBadge(int i){
    if(!badgeDown || badgeWait>0 || unit[i].role!=CIVIL || !unit[i].active) return;
    if(dist2(pos(i),badgeSpot)>1.2f) return;
    badgeDown=0; sheriff=i; unit[i].role=SHERIFF;
    unit[i].think=nav[i]=0;
    notify(i==0 ? "You're the sheriff" : "Badge collected");
}
static void primary(void){
    if(!unit[0].active || state!=PLAY) return;
    if(shadow==0){
        if(tagCd>0){notify("Tag recharging");return;}
        int target=nearestTarget(0,2.2f);
        if(target<0) notify("Move closer");
        else tag(target);
    } else if(sheriff==0){
        if(signalTime<=0) notify("Wait for the trail");
        else if(!canCatch()) notify("Move closer");
        else endRound(CAUGHT);
    } else if(charge==3){
        revealTrail(6);charge=0;notify("Trail visible for 6s");
    } else notify("Collect 3 coins");
}
static void pickups(float dt){
    for(int i=0;i<COIN_N;i++){
        if(respawn[i]>0){
            respawn[i]=down(respawn[i],dt);
            if(respawn[i]<=0) token[i]=roam();
        } else if(unit[0].active && dist2(pos(0),token[i])<.85f){
            respawn[i]=4;
            award(1);
            if(unit[0].role==CIVIL && charge<3) charge++;
        }
    }
    badgeWait=down(badgeWait,dt);
    if(badgeDown) for(int i=0;i<PEOPLE;i++) takeBadge(i);
}
static Pos flee(int i,int threat){
    Pos best=pos(i); float value=-1e6f;
    for(int k=0;k<12;k++){
        Pos p=roam();
        float s=dist2(pos(threat),p)-.23f*dist2(pos(i),p);
        if(s>value){value=s;best=p;}
    }
    return best;
}
static void botGoal(int i){
    Agent *b=&unit[i];
    b->think=.45f+pick(30)*.01f;
    if(state!=PLAY){b->goal=roam();b->think=3.8f;return;}
    if(shadow==0 && i==sheriff && signalTime>0 && signalAge<=aiDelay){b->goal=pos(i);b->think=.1f;return;}
    if(i==shadow){
        if(signalTime>0 && sheriff>=0) b->goal=flee(i,sheriff);
        else{
            int target=-1;
            float score=1e6f;
            for(int j=0;j<PEOPLE;j++) if(i!=j && unit[j].active){
                float d=dist2(pos(i),pos(j));
                if(j==0 && timer>ROUND_TIME-10) d+=500;
                if(j==sheriff) d+=10;
                if(d<score){target=j;score=d;}
            }
            if(target>=0) b->goal=pos(target);
        }
        b->think=.26f;
    } else if(i==sheriff && signalTime>0 && signalAge>aiDelay){
        b->goal=pos(shadow); b->think=.18f;
    } else if(badgeDown && i!=sheriff){
        b->goal=badgeSpot;
    } else if(signalTime>0 && i!=sheriff){
        b->goal=flee(i,shadow); b->think=1.0f;
    } else{
        b->goal=roam(); b->think=2.8f;
    }
}
static void botsTick(float dt){
    for(int i=1;i<PEOPLE;i++){
        Agent *b=&unit[i];
        if(!b->active) continue;
        b->think-=dt;nav[i]-=dt;
        if(b->think<=0 || dist2(b->goal,pos(i))<.12f){
            botGoal(i);nav[i]=0;
        }
        if(nav[i]<=0 || dist2(way[i],pos(i))<.025f){
            way[i]=route(pos(i),b->goal);nav[i]=.28f;
        }
        float dx=way[i].x-b->p.x,dz=way[i].z-b->p.z;
        float len=sqrtf(dx*dx+dz*dz);
        float speed=1.65f;
        if(state==PLAY){
            if(i==shadow) speed=3.5f;
            else if(i==sheriff && signalTime>0 && signalAge>aiDelay) speed=shadow==0?2.4f:3.4f;
            else speed=signalTime>0?3.0f:2.1f;
        }
        float k=fminf(1,speed*dt/fmaxf(len,.001f));
        if(!stepActor(i,dx*k,dz*k)) nav[i]=0;
    }
    if(state!=PLAY) return;
    if(sheriff>0 && signalAge>aiDelay && canCatch()){
        endRound(CAUGHT);return;
    }
    if(shadow>0 && tagCd<=0){
        int j=nearestTarget(shadow,1.32f);
        if(j==0 && timer>ROUND_TIME-10 && survivors()>2) return;
        if(j>=0) tag(j);
    }
}

// Each shirt has a fixed price and may only be purchased once.
static void openPage(int which){
    page=which;ask=0;openedTime=noticeTime=0;
    cursor=worn;
    if(which==SHOP){
        cursor=1;
        for(int i=1;i<SKINS;i++) if(!(owned&(1u<<i))){cursor=i;break;}
    }
}
static void pageInput(unsigned pressed){
    if(pressed&PSP_CTRL_CIRCLE){
        if(ask) ask=0;
        else openPage(NONE);
        return;
    }
    if(pressed&PSP_CTRL_SQUARE){openPage(page==WARDROBE?NONE:WARDROBE);return;}
    if(pressed&PSP_CTRL_TRIANGLE){openPage(page==SHOP?NONE:SHOP);return;}
    int dir=!!(pressed&PSP_CTRL_RIGHT)-!!(pressed&PSP_CTRL_LEFT);
    if(dir){
        ask=0;openedTime=noticeTime=0;
        do cursor=(cursor+dir+SKINS)%SKINS;
        while(page==SHOP ? cursor==0 : !(owned&(1u<<cursor)));
        return;
    }
    if(!(pressed&PSP_CTRL_CROSS)) return;
    if(page==SHOP && !(owned&(1u<<cursor))){
        if(coins<outfit[cursor].price){notify("Not enough coins");return;}
        if(!ask){ask=1;return;}
        ask=0; coins-=outfit[cursor].price; owned|=1u<<cursor;
        openedTime=1.8f;notify("Shirt purchased");
    }else{
        if(!(owned&(1u<<cursor))) return;
        notify("Equipped");
    }
    worn=cursor;
    unit[0].p.shirt=outfit[worn].base;
    dirty=1;
}

static void movePlayer(SceCtrlData pad,float dt){
    if(pad.Buttons&PSP_CTRL_LEFT) camera-=2.35f*dt;
    if(pad.Buttons&PSP_CTRL_RIGHT) camera+=2.35f*dt;
    if(!unit[0].active) return;
    float mx=(pad.Lx-128)/128.0f,mz=(128-pad.Ly)/128.0f;
    float len=sqrtf(mx*mx+mz*mz);
    if(len<.18f){unit[0].moving=0;return;}
    float s=PLAYER_SPEED*dt/fmaxf(len,1);
    stepActor(0,s*(mx*cosf(camera)-mz*sinf(camera)),s*(-mx*sinf(camera)-mz*cosf(camera)));
}
static void cycleViewer(void){
    for(int k=0;k<PEOPLE;k++){
        viewer=(viewer+1)%PEOPLE;
        if(unit[viewer].active) return;
    }
}

static void tick(SceCtrlData pad,unsigned pressed,float dt){
    clockTime+=dt;
    noticeTime=down(noticeTime,dt);
    openedTime=down(openedTime,dt);
    saveFlash=down(saveFlash,dt);
    exitWarn=down(exitWarn,dt);
    retryIn=down(retryIn,dt);
    if(page){pageInput(pressed);return;}
    if(state==MENU || state==LOBBY || state==PLAY){
        if(pressed&PSP_CTRL_SQUARE){openPage(WARDROBE);return;}
        if(pressed&PSP_CTRL_TRIANGLE){openPage(SHOP);return;}
    }
    if(state==MENU){
        if(pressed&PSP_CTRL_CROSS) enterLobby();
        else botsTick(dt);
        return;
    }
    timer=down(timer,dt);
    if(state==RESULTS){
        if(!timer || (pressed&PSP_CTRL_CROSS)) enterLobby();
        return;
    }
    if(state==LOBBY){
        if(!timer || (pressed&PSP_CTRL_CROSS)) beginDeal();
        else{movePlayer(pad,dt);botsTick(dt);}
        return;
    }
    if(state==REVEAL){
        if(!timer){state=PLAY;timer=ROUND_TIME;}
        return;
    }
    if(!timer){endRound(TIMEOUT);return;}
    if(!unit[0].active){
        if(pressed&PSP_CTRL_CROSS){enterLobby();return;}
        if((pressed&PSP_CTRL_CIRCLE) || !unit[viewer].active) cycleViewer();
    }
    tagCd=down(tagCd,dt);
    signalTime=down(signalTime,dt);
    signalAge+=dt;
    movePlayer(pad,dt);
    pickups(dt);
    if(pressed&PSP_CTRL_CIRCLE) primary();
    if(state==PLAY) botsTick(dt);
    if(!unit[viewer].active) cycleViewer();
}

// Office with two rows of desks and partitions.
static float eyeX,eyeZ;
static void studio(void){
    floorTiles(10,RGB(154,172,187));
    for(int side=-1;side<=1;side+=2){
        for(int i=-8;i<=8;i+=4){
            if(eyeZ*side<9.7f){
                cube(i,1.7f,side*10,4,3.4f,.28f,RGB(203,215,224));
                cube(i,2.14f,side*9.8f,3.4f,1.58f,.08f,RGB(68,128,163));
                cube(i,2.14f,side*9.74f,.09f,1.58f,.06f,RGB(211,226,230));
                cube(i,.23f,side*9.81f,4,.46f,.1f,RGB(46,77,113));
            }
            if(eyeX*side<9.7f){
                cube(side*10,1.7f,i,.28f,3.4f,4,RGB(189,201,210));
                cube(side*9.81f,.98f,i,.08f,.2f,4,RGB(236,162,72));
                cube(side*9.81f,.24f,i,.08f,.48f,4,RGB(46,77,113));
            }
        }
    }
    for(int i=0;i<COUNT(desks);i++){
        float x=desks[i].x,z=desks[i].z;
        if(i>=4){
            cube(x,.86f,z,1.36f,1.72f,2.72f,RGB(47,86,104));
            cube(x,1.76f,z,1.38f,.08f,2.75f,RGB(92,198,178));
            continue;
        }
        cube(x,.92f,z,4.2f,.17f,1.66f,RGB(150,95,64));
        for(int k=-1;k<=1;k+=2){
            cube(x+1.84f*k,.43f,z,.36f,.86f,1.48f,RGB(59,70,83));
            cube(x+1.05f*k,1.31f,z,.16f,.62f,.15f,RGB(49,60,76));
            cube(x+1.05f*k,1.56f,z,1.19f,.71f,.16f,RGB(30,44,59));
            cube(x+1.05f*k,1.56f,z+(z>0?-.1f:.1f),1.04f,.55f,.02f,RGB(74,175,205));
            cube(x+1.05f*k,1.03f,z+(z>0?-.49f:.49f),.94f,.05f,.29f,RGB(68,78,93));
        }
    }
}
static void coinModel(Pos p,int i){
    sceGumPushMatrix();
    ScePspFVector3 at={p.x,.69f+.1f*sinf(clockTime*3+i),p.z};
    sceGumTranslate(&at);
    sceGumRotateY(clockTime*2+i);
    cube(0,0,0,.44f,.52f,.15f,RGB(255,197,36));
    cube(0,0,0,.56f,.36f,.14f,RGB(255,218,57));
    cube(0,0,0,.09f,.28f,.18f,RGB(255,248,174));
    sceGumPopMatrix();
}
static void actor(int i){
    Agent *u=&unit[i];
    if(!u->active) return;
    Person p=u->p;
    person(p,u->phase,u->moving);
    if(i==0){
        sceGumPushMatrix();
        ScePspFVector3 v={p.x,0,p.z};
        sceGumTranslate(&v);sceGumRotateY(p.a);
        cube(0,1.17f,0,.732f,.118f,.42f,outfit[worn].stripe);
        if(worn>=2) cube(0,.99f,0,.732f,.055f,.42f,outfit[worn].stripe);
        sceGumPopMatrix();
    }
    if(state!=PLAY) return;
    if(i==shadow && signalTime>0){
        float y=2.74f+.09f*sinf(7*clockTime);
        cube(p.x,y,p.z,.17f,.42f,.17f,roleColor[SHADOW]);
        cube(p.x,y-.34f,p.z,.13f,.13f,.13f,roleColor[SHADOW]);
    }
}

// Embedded 5x7 Latin bitmap font. One row per byte, with bit 4 at the left.
static const unsigned char font5[128][7] = {
    ['0']={14,17,19,21,25,17,14}, ['1']={4,12,4,4,4,4,14},
    ['2']={14,17,1,2,4,8,31},     ['3']={30,1,1,14,1,1,30},
    ['4']={2,6,10,18,31,2,2},     ['5']={31,16,16,30,1,1,30},
    ['6']={14,16,16,30,17,17,14}, ['7']={31,1,2,4,8,8,8},
    ['8']={14,17,17,14,17,17,14}, ['9']={14,17,17,15,1,1,14},
    [':']={0,4,4,0,4,4,0},        ['.']={0,0,0,0,0,6,6},
    ['!']={4,4,4,4,4,0,4},        ['?']={14,17,1,2,4,0,4},
    ['/']={1,1,2,4,8,16,16},      ['-']={0,0,0,31,0,0,0},
    ['+']={0,4,4,31,4,4,0},       [39]={4,4,8,0,0,0,0},
    ['A']={14,17,17,31,17,17,17}, ['B']={30,17,17,30,17,17,30},
    ['C']={14,17,16,16,16,17,14}, ['D']={30,17,17,17,17,17,30},
    ['E']={31,16,16,30,16,16,31}, ['F']={31,16,16,30,16,16,16},
    ['G']={14,17,16,23,17,17,15}, ['H']={17,17,17,31,17,17,17},
    ['I']={14,4,4,4,4,4,14},      ['J']={7,2,2,2,2,18,12},
    ['K']={17,18,20,24,20,18,17}, ['L']={16,16,16,16,16,16,31},
    ['M']={17,27,21,21,17,17,17}, ['N']={17,25,25,21,19,19,17},
    ['O']={14,17,17,17,17,17,14}, ['P']={30,17,17,30,16,16,16},
    ['Q']={14,17,17,17,21,18,13}, ['R']={30,17,17,30,20,18,17},
    ['S']={15,16,16,14,1,1,30},   ['T']={31,4,4,4,4,4,4},
    ['U']={17,17,17,17,17,17,14}, ['V']={17,17,17,17,17,10,4},
    ['W']={17,17,17,21,21,21,10}, ['X']={17,17,10,4,10,17,17},
    ['Y']={17,17,10,4,4,4,4},     ['Z']={31,1,2,4,8,16,31},
    ['a']={0,0,14,1,15,17,15},    ['b']={16,16,30,17,17,17,30},
    ['c']={0,0,15,16,16,16,15},   ['d']={1,1,15,17,17,17,15},
    ['e']={0,0,14,17,31,16,14},   ['f']={6,9,8,28,8,8,8},
    ['g']={0,15,17,17,15,1,14},   ['h']={16,16,30,17,17,17,17},
    ['i']={4,0,12,4,4,4,14},      ['j']={4,0,12,4,4,4,24},
    ['k']={16,16,18,20,24,20,18}, ['l']={12,4,4,4,4,4,14},
    ['m']={0,0,26,21,21,21,21},   ['n']={0,0,30,17,17,17,17},
    ['o']={0,0,14,17,17,17,14},   ['p']={0,30,17,17,30,16,16},
    ['q']={0,15,17,17,15,1,1},    ['r']={0,0,22,25,16,16,16},
    ['s']={0,0,15,16,14,1,30},    ['t']={8,8,30,8,8,9,6},
    ['u']={0,0,17,17,17,19,13},   ['v']={0,0,17,17,17,10,4},
    ['w']={0,0,17,17,21,21,10},   ['x']={0,0,17,10,4,10,17},
    ['y']={0,17,17,17,15,1,14},   ['z']={0,0,31,2,4,8,31}
};

typedef struct { unsigned int c; float x,y,z; } UiPoint;
static UiPoint *ui;
static int used;

static void box(int x, int y, int w, int h, unsigned int c) {
    if (used + 2 > UI_CAP || w <= 0 || h <= 0) return;
    ui[used++] = (UiPoint){c, x, y, 0};
    ui[used++] = (UiPoint){c, x+w, y+h, 0};
}

static void label(int cx, int y, int k, unsigned int c, const char *s) {
    int x = cx - (6*(int)strlen(s)-1)*k/2;
    while (*s) {
        unsigned char ch = (unsigned char)*s++;
        if (ch!=' ') {
            if (ch>=128) ch='?';
            int baseline = y + (strchr("gpqy",ch) ? k : 0);
            for (int r=0; r<7; r++) {
                unsigned bits = font5[ch][r];
                for (int j=0; j<5;) {
                    if (!(bits & (16u >> j))) { j++; continue; }
                    int first = j;
                    while (j<5 && (bits & (16u >> j))) j++;
                    box(x+first*k, baseline+r*k, (j-first)*k, k, c);
                }
            }
        }
        x += 6*k;
    }
}

#define NAVY RGB(18,25,43)
#define SLATE RGB(34,46,69)
#define INK RGB(9,16,31)
#define WHITE RGB(250,251,255)
#define SUB RGB(174,197,224)
#define AQUA RGB(96,243,201)
#define GOLD RGB(255,211,81)
#define RED RGB(255,110,132)
#define BLUE RGB(88,194,255)

static void card(int x,int y,int w,int h,unsigned c){
    box(x+3,y+3,w,h,INK);
    box(x,y,w,h,c);
}
static void key(int x,int y,int b,unsigned c){
    if(b==0){
        for(int i=0;i<7;i++){box(x+2*i,y+2*i,3,3,c);box(x+12-2*i,y+2*i,3,3,c);}
    }else if(b==1){
        box(x+3,y,9,3,c);box(x+3,y+12,9,3,c);
        box(x,y+3,3,9,c);box(x+12,y+3,3,9,c);
        for(int i=0;i<2;i++){box(x+1,y+1+10*i,3,3,c);box(x+11,y+1+10*i,3,3,c);}
    }else if(b==2){
        box(x,y,15,3,c);box(x,y+12,15,3,c);
        box(x,y+2,3,11,c);box(x+12,y+2,3,11,c);
    }else{
        for(int i=0;i<7;i++){box(x+6-i,y+2*i,3,3,c);box(x+6+i,y+2*i,3,3,c);}
        box(x,y+12,15,3,c);
    }
}
static void coinPanel(void){
    char s[16]; snprintf(s,sizeof s,"%d",coins);
    card(370,8,101,30,NAVY);
    box(379,16,14,14,GOLD);box(377,19,18,8,GOLD);
    box(384,19,4,8,RGB(193,133,33));
    label(432,16,2,GOLD,s);
    if(saveFlash>0) box(372,35,97,3,AQUA);
}
static void clockPanel(const char *title){
    char s[20];int t=(int)ceilf(timer);
    snprintf(s,sizeof s,"%02d:%02d",t/60,t%60);
    card(163,8,154,50,NAVY);
    label(240,14,2,SUB,title);
    label(240,32,3,WHITE,s);
}
static void toolsBar(void){
    card(9,231,167,32,NAVY);
    key(20,239,2,RGB(255,156,213));
    label(103,240,2,WHITE,"Inventory");
    card(340,231,131,32,NAVY);
    key(352,239,3,AQUA);
    label(415,240,2,WHITE,"Clothes");
}
static void insignia(int cx,int cy,int r){
    static const unsigned short shapes[3][11]={
        {1023,1023,1023,1023,1023,1023,510,252,120,48,0},
        {32,32,112,2047,1022,508,248,508,396,774,0},
        {0,1022,2047,2047,1193,1595,2047,910,0,0,0}
    };
    for(int j=0;j<11;j++)for(int i=0;i<11;i++)
        if(shapes[r][j]&(1024>>i)) box(cx-22+i*4,cy-22+j*4,4,4,roleColor[r]);
    if(r==CIVIL){box(cx-4,cy-15,4,19,NAVY);box(cx-11,cy-8,18,4,NAVY);}
    if(r==SHERIFF) box(cx-3,cy-6,6,6,NAVY);
}
static void titleScreen(void){
    coinPanel();
    card(28,32,286,181,NAVY);
    box(28,32,5,181,AQUA);
    label(171,47,5,WHITE,"Kublox");
    for(int i=0;i<3;i++) insignia(95+76*i,114,i);
    box(52,148,238,43,AQUA);
    key(121,161,0,INK);
    label(185,157,3,INK,"Play");
    toolsBar();
}
static void showRole(void){
    int r=unit[0].role;
    unsigned c=roleColor[r];
    static const char *hint[3][2]={
        {"Collect 3 coins","Press Circle to show the trail"},
        {"Follow the red trail","Press Circle when close"},
        {"Get close and press Circle","Tagging reveals your location"}
    };
    card(46,49,388,173,NAVY);
    box(46,49,388,4,c);
    label(240,66,2,SUB,"Your role");
    insignia(121,117,r);
    label(279,101,4,c,roleName[r]);
    label(240,153,2,WHITE,hint[r][0]);
    label(240,178,2,WHITE,hint[r][1]);
    box(46,217,(int)(388*timer/SHOW_TIME),5,c);
}
// The minimap rotates with the camera.
static void pip(Pos p,int w,unsigned c){
    float co=cosf(camera),si=sinf(camera);
    int x=426+(int)((p.x*co-p.z*si)*2.99f);
    int y=214+(int)((p.x*si+p.z*co)*2.99f);
    box(x-w/2,y-w/2,w,w,c);
}
static void radar(void){
    card(381,169,90,90,NAVY);
    box(424,175,2,78,SLATE);box(387,213,78,2,SLATE);
    for(int i=0;i<COUNT(desks);i++) pip((Pos){desks[i].x,desks[i].z},7,SLATE);
    for(int i=0;i<COIN_N;i++) if(!respawn[i]) pip(token[i],3,GOLD);
    for(int i=0;i<PEOPLE;i++) if(unit[i].active && i!=viewer) pip(pos(i),4,SUB);
    if(signalTime>0) pip(pos(shadow),7,RED);
    if(signalTime>0 && sheriff>=0 && shadow==0) pip(pos(sheriff),7,BLUE);
    if(badgeDown) pip(badgeSpot,7,BLUE);
    pip(pos(viewer),5,WHITE);
}
static void playHud(void){
    char s[64];
    int r=unit[0].role;
    unsigned color=roleColor[r];
    coinPanel();
    clockPanel("Round");
    card(9,8,135,50,NAVY);
    label(76,15,2,color,unit[0].active?roleName[r]:"Spectating");
    snprintf(s,sizeof s,"Players: %d",survivors());
    label(76,36,2,WHITE,s);
    radar();
    if(!unit[0].active){
        card(9,205,286,54,NAVY);
        key(19,213,1,RED);label(153,214,2,WHITE,"Next player");
        key(19,237,0,BLUE);label(153,238,2,WHITE,"To lobby");
        return;
    }
    const char *prompt="";
    int ready=0;
    if(r==SHADOW){
        if(tagCd>0){snprintf(s,sizeof s,"Tag ready in %ds",(int)ceilf(tagCd)); prompt=s;}
        else{
            ready=nearestTarget(0,2.2f)>=0;
            prompt=ready?"Tag player":"Move closer";
        }
    }else if(r==SHERIFF){
        ready=canCatch();
        prompt=ready?"Catch":signalTime>0?"Follow the red trail":"Wait for the trail";
    }else{
        ready=charge==3;
        snprintf(s,sizeof s,"Coins: %d/3",charge);
        prompt=ready?"Reveal trail":badgeDown?"Grab the blue badge":s;
    }
    card(9,225,297,34,ready?color:NAVY);
    key(22,234,1,ready?INK:color); label(173,235,2,ready?INK:WHITE,prompt);
    if(signalTime>0){
        box(165,61,(int)(150*fminf(1,signalTime/6)),4,RED);
    }
}
static void results(void){
    unsigned color=myWin()?AQUA:RED;
    char s[72];
    card(55,42,370,189,NAVY);
    box(55,42,370,4,color);
    label(240,60,4,color,myWin()?"Victory":"Defeat");
    label(240,104,2,WHITE,finishReason==CAUGHT?"Sheriff caught the murderer":
         finishReason==LAST_ONE?"Only the murderer remains":"Time's up");
    snprintf(s,sizeof s,"Coins: %d   Bonus: %d",earned-bonus,bonus);
    label(240,135,2,GOLD,s);
    snprintf(s,sizeof s,"Total coins: %d",coins);
    label(240,158,2,SUB,s);
    key(176,194,0,BLUE);label(252,194,2,WHITE,"To lobby");
}
static void drawShirt(int x,int y,int k){
    unsigned c=outfit[k].base,b=outfit[k].stripe;
    box(x-36,y,72,22,c);box(x-23,y+16,46,40,c);
    box(x-23,y+30,46,7,b);
    if(k>=2) box(x-23,y+42,46,3,b);
    box(x-11,y,22,6,SLATE);box(x-7,y+6,14,4,SLATE);
    box(x+8,y+14,8,8,WHITE);
}
static void catalog(void){
    char s[80];
    int have=!!(owned&(1u<<cursor));
    const Outfit *o=&outfit[cursor];
    card(38,22,404,232,NAVY);
    label(178,37,3,WHITE,page==SHOP?"Clothes":"Inventory");
    box(322,33,104,29,SLATE);box(331,41,13,13,GOLD);
    snprintf(s,sizeof s,"%d",coins); label(384,40,2,GOLD,s);
    box(54,78,372,102,SLATE);
    for(int i=0;i<8;i++){
        box(65+2*i,126-2*i,4,4,WHITE);box(65+2*i,126+2*i,4,4,WHITE);
        box(411-2*i,126-2*i,4,4,WHITE);box(411-2*i,126+2*i,4,4,WHITE);
    }
    int lift=openedTime>0 ? (int)(9*fabsf(sinf(openedTime*7))):0;
    drawShirt(141,101-lift,cursor);

    label(289,93,2,SUB,"Shirt");
    label(289,117,3,WHITE,o->name);
    if(!have) snprintf(s,sizeof s,"%d coins",o->price);
    else snprintf(s,sizeof s,"%s",cursor==worn?"Equipped":"Owned");
    label(289,153,2,have?AQUA:GOLD,s);
    box(54,192,243,32,ask?GOLD:AQUA);
    key(65,200,0,INK);
    label(184,201,2,INK,ask?"Confirm":!have?"Buy shirt":cursor==worn?"Equipped":"Equip");
    key(313,200,1,RED);label(381,201,2,WHITE,ask?"Cancel":"Back");
    int n=page==SHOP ? SKINS-1:0;
    if(page==WARDROBE) for(int i=0;i<SKINS;i++) if(owned&(1u<<i)) n++;
    int x=240-10*n;
    for(int i=0;i<SKINS;i++){
        if(page==SHOP ? i==0 : !(owned&(1u<<i))) continue;
        box(x+2,236,16,5,cursor==i?WHITE:outfit[i].base);x+=20;
    }
}
static void panels(void){
    ui=sceGuGetMemory(UI_CAP*sizeof(UiPoint));used=0;
    if(page) catalog();
    else if(state==MENU) titleScreen();
    else if(state==LOBBY){
        coinPanel();clockPanel("Starts in");toolsBar();
        card(161,186,158,32,NAVY);key(174,194,0,BLUE);label(252,195,2,WHITE,"Start");
    }else if(state==REVEAL) showRole();
    else if(state==PLAY) playHud();
    else results();
    if(noticeTime>0){
        int y=page?65:state==PLAY?77:198;
        box(84,y,312,23,INK);label(240,y+5,2,GOLD,notice);
    }
    if((saveError || restoreWarn) && exitWarn<=0){
        int warningY=page ? 1 : state==LOBBY || state==PLAY ? 111 : state==MENU ? 3 : 238;
        box(36,warningY,408,20,INK);
        label(240,warningY+2,2,saveError?RED:GOLD,saveError?"Save failed":
            restoreWarn==1?"Backup save loaded":"Could not read save");
    }
    if(exitWarn>0){
        card(33,89,414,90,INK);
        label(240,103,2,RED,"Progress not saved");
        label(240,135,2,WHITE,"Press START again to exit");
    }
    sceGuDisable(GU_DEPTH_TEST);sceGuDisable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   used,0,ui);
    sceGuEnable(GU_DEPTH_TEST);
}

static void initGraphics(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT,list);
    sceGuDrawBuffer(GU_PSM_8888,(void*)0,512);
    sceGuDispBuffer(480,272,(void*)0x88000,512);
    sceGuDepthBuffer((void*)0x110000,512);
    sceGuOffset(2048-240,2048-136);
    sceGuViewport(2048,2048,480,272);
    sceGuDepthRange(65535,0);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuScissor(0,0,480,272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);
    sceGuFinish();
    sceGuSync(0,0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

static void drawFrame(void){
    sceGuStart(GU_DIRECT,list);
    sceGuClearColor(RGB(145,195,235));
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);
    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(65.0f,480.0f/272.0f,0.1f,100.0f);
    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();
    Pos focus=pos(viewer);
    float distance=4.6f;
    if(state==MENU && !page){
        focus.x=-2.4f;
        focus.z=3.5f;
        distance=6.0f;
    }
    eyeX=focus.x+sinf(camera)*distance;
    eyeZ=focus.z+cosf(camera)*distance;
    if(!officeMap() && state!=MENU){
        // Move the camera closer when tall objects obstruct the view.
        for(float d=.9f;d<distance;d+=.25f){
            float x=focus.x+sinf(camera)*d,z=focus.z+cosf(camera)*d;
            int hit=0;
            for(int i=1;i<=7;i++){
                if(fabsf(x-yard[i].x)<yard[i].hw+.4f &&
                   fabsf(z-yard[i].z)<yard[i].hd+.4f) hit=1;
            }
            if(hit){eyeX=x;eyeZ=z;break;}
        }
    }
    ScePspFVector3 eye={eyeX,officeMap()?4.6f:3.65f,eyeZ};
    ScePspFVector3 target={focus.x,1.15f,focus.z},up={0,1,0};
    sceGumLookAt(&eye,&target,&up);
    sceGumMatrixMode(GU_MODEL);sceGumLoadIdentity();
    if(officeMap()) studio();else lobby();
    if(state==PLAY){
        for(int i=0;i<COIN_N;i++) if(respawn[i]<=0) coinModel(token[i],i);
        if(badgeDown){
            float y=.92f+.13f*sinf(clockTime*4);
            cube(badgeSpot.x,y,badgeSpot.z,.65f,.65f,.65f,BLUE);
            cube(badgeSpot.x,y,badgeSpot.z,.25f,.81f,.81f,WHITE);
        }
    }
    for(int i=0;i<PEOPLE;i++) actor(i);
    panels();
    sceGuFinish();sceGuSync(0,0);
    sceDisplayWaitVblankStart();sceGuSwapBuffers();
}

int main(int argc,char **argv){
    initGraphics();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    loadProfile(argc>0?argv[0]:NULL);
    unsigned long long last=sceKernelGetSystemTimeWide();
    rng=(unsigned)(last^(last>>32))|1u;
    state=MENU;resetPeople();
    SceCtrlData pad={0};
    unsigned previous=0;
    for(;;){
        sceCtrlReadBufferPositive(&pad,1);
        unsigned long long now=sceKernelGetSystemTimeWide();
        float dt=fminf(.1f,(now-last)/1000000.0f);
        last=now;
        unsigned pressed=pad.Buttons&~previous;
        previous=pad.Buttons;
        if(pressed&PSP_CTRL_START){
            if(saveProfile() || exitWarn>0) break;
            exitWarn=4.0f;
        }
        if(pressed&PSP_CTRL_CROSS){
            rng^=(unsigned)now;
            if(!rng) rng=1;
        }
        tick(pad,pressed,dt);
        if(dirty && (!saveError || !retryIn || (pressed&PSP_CTRL_CROSS))) saveProfile();
        drawFrame();
    }
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
