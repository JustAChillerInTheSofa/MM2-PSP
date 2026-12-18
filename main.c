
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

PSP_MODULE_INFO("MM2 Offline 3D", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define PI 3.14159265f

static unsigned int list[262144]
    __attribute__((aligned(16)));

typedef struct {
    unsigned int color;
    float x, y, z;
} Vertex;

typedef struct {
    float x, z, angle;
} Character;

Character player = {0, 0, 0};

Character bots[5] = {
    {-4, -4, 0},
    {4, -4, 1},
    {-4, 4, 2},
    {4, 4, 3},
    {0, 5, 4}
};

float cameraAngle = 0;
float walkTime = 0;

static void cube(float x, float y, float z,
                 float w, float h, float d,
                 unsigned int color) {

    float a = x - w / 2;
    float b = x + w / 2;
    float c = y - h / 2;
    float e = y + h / 2;
    float f = z - d / 2;
    float g = z + d / 2;

    float points[8][3] = {
        {a,c,f}, {b,c,f}, {b,e,f}, {a,e,f},
        {a,c,g}, {b,c,g}, {b,e,g}, {a,e,g}
    };

    int indices[36] = {
        0,1,2, 0,2,3,
        5,4,7, 5,7,6,
        4,0,3, 4,3,7,
        1,5,6, 1,6,2,
        3,2,6, 3,6,7,
        4,5,1, 4,1,0
    };

    Vertex *v = sceGuGetMemory(
        sizeof(Vertex) * 36
    );

    for(int i = 0; i < 36; i++) {
        int p = indices[i];
        v[i].color = color;
        v[i].x = points[p][0];
        v[i].y = points[p][1];
        v[i].z = points[p][2];
    }

    sceGumDrawArray(
        GU_TRIANGLES,
        GU_COLOR_8888 |
        GU_VERTEX_32BITF |
        GU_TRANSFORM_3D,
        36, 0, v
    );
}

static void character(Character p,
                      unsigned int shirt,
                      float phase) {

    sceGumPushMatrix();

    ScePspFVector3 pos = {p.x, 0, p.z};
    sceGumTranslate(&pos);
    sceGumRotateY(p.angle);

    float swing = sinf(phase) * 0.18f;

    unsigned int skin = 0xff8ccfff;
    unsigned int pants = 0xff553322;

    // Head
    cube(0, 1.85f, 0,
         0.55f, 0.55f, 0.55f, skin);

    // Torso
    cube(0, 1.2f, 0,
         0.65f, 0.75f, 0.35f, shirt);

    // Arms
    cube(-0.48f, 1.2f, swing,
         0.25f, 0.75f, 0.3f, skin);

    cube(0.48f, 1.2f, -swing,
         0.25f, 0.75f, 0.3f, skin);

    // Legs
    cube(-0.18f, 0.4f, -swing,
         0.3f, 0.8f, 0.35f, pants);

    cube(0.18f, 0.4f, swing,
         0.3f, 0.8f, 0.35f, pants);

    sceGumPopMatrix();
}

static void map(void) {

    // Floor tiles
    for(int x = -7; x < 7; x++) {
        for(int z = -7; z < 7; z++) {
            unsigned int color =
                ((x + z) & 1)
                ? 0xffb0b0b0
                : 0xff909090;

            cube(x + 0.5f, -0.1f,
                 z + 0.5f,
                 1, 0.2f, 1, color);
        }
    }

    // Outer walls
    cube(0, 1.5f, -7, 14, 3, 0.3f,
         0xffddd0b0);

    cube(0, 1.5f, 7, 14, 3, 0.3f,
         0xffddd0b0);

    cube(-7, 1.5f, 0, 0.3f, 3, 14,
         0xffddd0b0);

    cube(7, 1.5f, 0, 0.3f, 3, 14,
         0xffddd0b0);

    // Furniture
    cube(-5, 0.5f, -5,
         1.5f, 1, 1, 0xff446688);

    cube(5, 0.5f, 5,
         1.5f, 1, 1, 0xff446688);
}

static float clamp(float v) {
    if(v < -6.3f) return -6.3f;
    if(v > 6.3f) return 6.3f;
    return v;
}

int main(void) {

    sceGuInit();

    sceGuStart(GU_DIRECT, list);

    sceGuDrawBuffer(
        GU_PSM_8888, (void*)0, 512);

    sceGuDispBuffer(
        480, 272, (void*)0x88000, 512);

    sceGuDepthBuffer(
        (void*)0x110000, 512);

    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);

    sceGuDepthRange(65535, 0);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);

    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);

    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(
        PSP_CTRL_MODE_ANALOG);

    SceCtrlData pad;

    while(1) {

        sceCtrlReadBufferPositive(&pad, 1);

        if(pad.Buttons & PSP_CTRL_START)
            break;

        if(pad.Buttons & PSP_CTRL_LEFT)
            cameraAngle -= 0.035f;

        if(pad.Buttons & PSP_CTRL_RIGHT)
            cameraAngle += 0.035f;

        float mx = (pad.Lx - 128) / 128.0f;
        float mz = (128 - pad.Ly) / 128.0f;

        if(fabsf(mx) < 0.15f) mx = 0;
        if(fabsf(mz) < 0.15f) mz = 0;

        float dx = mx * cosf(cameraAngle)
                 - mz * sinf(cameraAngle);

        float dz = -mx * sinf(cameraAngle)
                 - mz * cosf(cameraAngle);

        if(mx != 0 || mz != 0) {
            player.x = clamp(player.x + dx * 0.06f);
            player.z = clamp(player.z + dz * 0.06f);
            player.angle = atan2f(dx, dz);
            walkTime += 0.18f;
        }

        for(int i = 0; i < 5; i++) {
            bots[i].angle +=
                0.006f * (i + 1);

            bots[i].x = clamp(
                bots[i].x +
                sinf(bots[i].angle) * 0.025f
            );

            bots[i].z = clamp(
                bots[i].z +
                cosf(bots[i].angle) * 0.025f
            );
        }

        sceGuStart(GU_DIRECT, list);

        sceGuClearColor(0xffbba080);
        sceGuClearDepth(0);

        sceGuClear(
            GU_COLOR_BUFFER_BIT |
            GU_DEPTH_BUFFER_BIT
        );

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(
            65.0f, 480.0f / 272.0f,
            0.1f, 100.0f
        );

        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();

        ScePspFVector3 eye = {
            player.x + sinf(cameraAngle) * 4,
            3.5f,
            player.z + cosf(cameraAngle) * 4
        };

        ScePspFVector3 target = {
            player.x, 1.2f, player.z
        };

        ScePspFVector3 up = {0, 1, 0};

        sceGumLookAt(&eye, &target, &up);

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        map();

        character(player, 0xff2277ee,
                  walkTime);

        for(int i = 0; i < 5; i++) {
            character(
                bots[i],
                0xff44aa44 + i * 0x00101000,
                walkTime + i
            );
        }

        sceGuFinish();
        sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    sceGuTerm();
    sceKernelExitGame();

    return 0;
}
