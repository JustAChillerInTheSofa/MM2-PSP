
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

PSP_MODULE_INFO("MM2 Offline 0.3", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define RGB(r,g,b) (0xff000000u | ((b)<<16) | ((g)<<8) | (r))

static unsigned int list[262144]
    __attribute__((aligned(16)));

typedef struct {
    unsigned int color;
    float x,y,z;
} Vertex;

typedef struct {
    float x,z,angle;
    unsigned int shirt,hair;
} Person;

Person player = {0,5,0,RGB(35,100,220),RGB(70,40,20)};

Person bots[5] = {
    {-5,-5,0,RGB(220,50,50),RGB(30,20,10)},
    {5,-5,1,RGB(50,180,80),RGB(230,180,50)},
    {-5,5,2,RGB(140,50,200),RGB(30,30,30)},
    {5,5,3,RGB(240,130,40),RGB(100,60,20)},
    {0,-6,4,RGB(230,230,230),RGB(20,20,20)}
};

float camera = 0;
float clockTime = 0;
float walk = 0;
int scene = 0;

unsigned int shade(unsigned int c,float k) {
    int r = (c & 255)*k;
    int g = ((c>>8)&255)*k;
    int b = ((c>>16)&255)*k;
    return RGB(r,g,b);
}

void cube(float x,float y,float z,
          float w,float h,float d,
          unsigned int color) {

    float a=x-w/2,b=x+w/2;
    float c=y-h/2,e=y+h/2;
    float f=z-d/2,g=z+d/2;

    float p[8][3]={
        {a,c,f},{b,c,f},{b,e,f},{a,e,f},
        {a,c,g},{b,c,g},{b,e,g},{a,e,g}
    };

    int idx[36]={
        0,1,2,0,2,3,
        5,4,7,5,7,6,
        4,0,3,4,3,7,
        1,5,6,1,6,2,
        3,2,6,3,6,7,
        4,5,1,4,1,0
    };

    float light[6]={0.8f,0.95f,0.65f,0.85f,1,0.5f};

    Vertex *v=sceGuGetMemory(sizeof(Vertex)*36);

    for(int i=0;i<36;i++){
        int j=idx[i];
        v[i].color=shade(color,light[i/6]);
        v[i].x=p[j][0];
        v[i].y=p[j][1];
        v[i].z=p[j][2];
    }

    sceGumDrawArray(
        GU_TRIANGLES,
        GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,
        36,0,v);
}

void limb(float x,float y,float z,
          float w,float h,float d,
          float angle,unsigned int color){

    sceGumPushMatrix();

    ScePspFVector3 p={x,y,z};
    sceGumTranslate(&p);
    sceGumRotateX(angle);

    cube(0,-h/2,0,w,h,d,color);

    sceGumPopMatrix();
}

void person(Person p,float phase,float moving){

    sceGumPushMatrix();

    ScePspFVector3 pos={p.x,0,p.z};
    sceGumTranslate(&pos);
    sceGumRotateY(p.angle);

    unsigned int skin=RGB(245,200,155);
    unsigned int pants=RGB(40,55,75);
    unsigned int shoes=RGB(35,35,35);

    float swing=sinf(phase)*0.55f*moving;

    // Head
    cube(0,1.92f,0,0.58f,0.58f,0.58f,skin);

    // Hair
    cube(0,2.23f,0,0.65f,0.15f,0.64f,p.hair);
    cube(0,2.03f,-0.29f,0.62f,0.35f,0.13f,p.hair);
    cube(-0.22f,2.15f,0.29f,0.2f,0.18f,0.12f,p.hair);

    // Eyes
    cube(-0.12f,1.98f,0.296f,0.065f,0.085f,0.015f,RGB(20,20,20));
    cube(0.12f,1.98f,0.296f,0.065f,0.085f,0.015f,RGB(20,20,20));

    // Smile
    cube(0,1.79f,0.296f,0.19f,0.035f,0.015f,RGB(65,35,25));
    cube(-0.09f,1.82f,0.296f,0.035f,0.06f,0.015f,RGB(65,35,25));
    cube(0.09f,1.82f,0.296f,0.035f,0.06f,0.015f,RGB(65,35,25));

    // Torso and shirt
    cube(0,1.22f,0,0.72f,0.8f,0.4f,p.shirt);
    cube(0,1.35f,0.205f,0.22f,0.25f,0.015f,RGB(240,240,240));

    // Animated arms
    limb(-0.51f,1.6f,0,0.27f,0.78f,0.3f,swing,skin);
    limb(0.51f,1.6f,0,0.27f,0.78f,0.3f,-swing,skin);

    // Animated legs
    limb(-0.18f,0.82f,0,0.33f,0.72f,0.35f,-swing,pants);
    limb(0.18f,0.82f,0,0.33f,0.72f,0.35f,swing,pants);

    // Shoes
    cube(-0.18f,0.07f,0.04f,0.34f,0.14f,0.43f,shoes);
    cube(0.18f,0.07f,0.04f,0.34f,0.14f,0.43f,shoes);

    sceGumPopMatrix();
}

void tree(float x,float z){

    cube(x,1.2f,z,0.5f,2.4f,0.5f,RGB(100,65,35));

    cube(x,2.7f,z,2.1f,1.5f,2.1f,RGB(45,130,45));
    cube(x,3.6f,z,1.5f,0.8f,1.5f,RGB(65,160,55));
}

void bench(float x,float z){

    cube(x,0.55f,z,2,0.15f,0.65f,RGB(130,80,40));
    cube(x,1.05f,z-0.3f,2,0.65f,0.12f,RGB(130,80,40));

    cube(x-0.7f,0.25f,z,0.15f,0.5f,0.5f,RGB(60,60,60));
    cube(x+0.7f,0.25f,z,0.15f,0.5f,0.5f,RGB(60,60,60));
}

void house(float x,float z){

    cube(x,1.7f,z,4,3.4f,3,RGB(145,100,60));
    cube(x,3.5f,z,4.4f,0.35f,3.4f,RGB(80,45,30));
    cube(x,3.8f,z,3.5f,0.3f,2.7f,RGB(100,55,35));
    cube(x,4.1f,z,2.5f,0.3f,2,RGB(100,55,35));

    // Door
    cube(x,0.95f,z+1.52f,0.9f,1.9f,0.1f,RGB(65,40,25));

    // Windows
    cube(x-1.2f,2,z+1.53f,0.8f,0.8f,0.08f,RGB(120,195,230));
    cube(x+1.2f,2,z+1.53f,0.8f,0.8f,0.08f,RGB(120,195,230));

    for(int i=0;i<8;i++){
        cube(x,0.2f+i*0.4f,z+1.51f,
             4,0.025f,0.03f,RGB(95,65,40));
    }
}

void fountain(){

    cube(0,0.15f,0,3.6f,0.3f,3.6f,RGB(170,170,170));

    cube(0,0.32f,0,3.2f,0.1f,3.2f,RGB(40,160,220));

    cube(0,0.45f,-1.7f,3.6f,0.6f,0.25f,RGB(190,190,190));
    cube(0,0.45f,1.7f,3.6f,0.6f,0.25f,RGB(190,190,190));
    cube(-1.7f,0.45f,0,0.25f,0.6f,3.6f,RGB(190,190,190));
    cube(1.7f,0.45f,0,0.25f,0.6f,3.6f,RGB(190,190,190));

    cube(0,0.9f,0,0.5f,1.6f,0.5f,RGB(200,200,200));
    cube(0,1.65f,0,1.4f,0.2f,1.4f,RGB(180,180,180));

    // Animated water particles
    for(int i=0;i<16;i++){
        float a=i*0.3927f;
        float t=fmodf(clockTime+i*0.06f,1);

        cube(cosf(a)*t,
             1.8f+1.5f*t-2.3f*t*t,
             sinf(a)*t,
             0.07f,0.16f,0.07f,
             RGB(100,210,255));
    }
}

void lobby(){

    cube(0,-0.15f,0,24,0.3f,24,RGB(70,140,55));

    // Stone paths
    for(int i=-9;i<10;i++){
        cube(i,0.01f,0,0.98f,0.05f,3.8f,RGB(170,170,165));
        cube(0,0.01f,i,3.8f,0.05f,0.98f,RGB(170,170,165));
    }

    fountain();

    house(-6,-8);
    house(6,-8);
    house(-6,8);

    tree(-9,-5);
    tree(9,-5);
    tree(-9,5);
    tree(9,5);

    bench(-5,3);
    bench(5,3);

    // Wooden perimeter
    for(int i=-10;i<=10;i+=2){
        cube(i,0.8f,-11,0.2f,1.6f,0.2f,RGB(115,75,40));
        cube(i,0.8f,11,0.2f,1.6f,0.2f,RGB(115,75,40));
    }

    cube(0,0.8f,-11,21,0.15f,0.15f,RGB(115,75,40));
    cube(0,0.8f,11,21,0.15f,0.15f,RGB(115,75,40));
}

void office(){

    cube(0,-0.15f,0,20,0.3f,20,RGB(145,145,145));

    cube(0,1.5f,-10,20,3,0.3f,RGB(210,205,190));
    cube(0,1.5f,10,20,3,0.3f,RGB(210,205,190));
    cube(-10,1.5f,0,0.3f,3,20,RGB(210,205,190));
    cube(10,1.5f,0,0.3f,3,20,RGB(210,205,190));

    for(int i=-6;i<=6;i+=4){

        cube(i,0.85f,-5,2.5f,0.15f,1.2f,RGB(120,80,45));
        cube(i-1,0.4f,-5,0.15f,0.8f,1,RGB(75,75,75));
        cube(i+1,0.4f,-5,0.15f,0.8f,1,RGB(75,75,75));

        // Computer monitor
        cube(i,1.35f,-5.3f,0.8f,0.6f,0.15f,RGB(30,30,30));
        cube(i,1.35f,-5.2f,0.65f,0.45f,0.02f,RGB(80,150,210));

        cube(i,0.5f,-3.5f,0.6f,0.1f,0.6f,RGB(45,45,45));
        cube(i,0.85f,-3.2f,0.6f,0.7f,0.12f,RGB(45,45,45));
    }
}

float clamp(float x){
    if(x<-9) return -9;
    if(x>9) return 9;
    return x;
}

int main(){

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

    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);

    sceGuFinish();
    sceGuSync(0,0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    SceCtrlData pad;
    unsigned int previous=0;

    while(1){

        sceCtrlReadBufferPositive(&pad,1);

        if(pad.Buttons & PSP_CTRL_START) break;

        unsigned int pressed=pad.Buttons & ~previous;
        previous=pad.Buttons;

        // Switch between lobby and office
        if(pressed & PSP_CTRL_TRIANGLE){
            scene=1-scene;
            player.x=0;
            player.z=5;
        }

        if(pad.Buttons & PSP_CTRL_LEFT) camera-=0.035f;
        if(pad.Buttons & PSP_CTRL_RIGHT) camera+=0.035f;

        float mx=(pad.Lx-128)/128.0f;
        float mz=(128-pad.Ly)/128.0f;

        if(fabsf(mx)<0.15f) mx=0;
        if(fabsf(mz)<0.15f) mz=0;

        float dx=mx*cosf(camera)-mz*sinf(camera);
        float dz=-mx*sinf(camera)-mz*cosf(camera);

        float moving=(mx!=0 || mz!=0);

        if(moving){

            float nx=clamp(player.x+dx*0.065f);
            float nz=clamp(player.z+dz*0.065f);

            if(scene || fabsf(nx)>2.1f || fabsf(nz)>2.1f){
                player.x=nx;
                player.z=nz;
            }

            player.angle=atan2f(dx,dz);
            walk+=0.18f;
        }

        clockTime+=0.016f;

        for(int i=0;i<5;i++){

            bots[i].angle+=0.007f*(i+1);

            bots[i].x=clamp(bots[i].x+sinf(bots[i].angle)*0.025f);
            bots[i].z=clamp(bots[i].z+cosf(bots[i].angle)*0.025f);
        }

        sceGuStart(GU_DIRECT,list);

        sceGuClearColor(RGB(145,195,235));
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(65,480.0f/272,0.1f,100);

        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();

        ScePspFVector3 eye={
            player.x+sinf(camera)*4.5f,
            3.5f,
            player.z+cosf(camera)*4.5f
        };

        ScePspFVector3 target={player.x,1.2f,player.z};
        ScePspFVector3 up={0,1,0};

        sceGumLookAt(&eye,&target,&up);

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        if(scene==0) lobby();
        else office();

        person(player,walk,moving);

        for(int i=0;i<5;i++){
            person(bots[i],clockTime*8+i,1);
        }

        sceGuFinish();
        sceGuSync(0,0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    sceGuTerm();
    sceKernelExitGame();

    return 0;
}
