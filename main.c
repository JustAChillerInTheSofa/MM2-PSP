#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspdebug.h>
#include <math.h>
#include <stdio.h>

PSP_MODULE_INFO("MM2 Offline 0.4", 0, 1, 0);

PSP_MAIN_THREAD_ATTR(
    THREAD_ATTR_USER | THREAD_ATTR_VFPU
);

#define RGB(r,g,b) \
    (0xff000000u | ((b)<<16) | ((g)<<8) | (r))

static unsigned int list[262144]
    __attribute__((aligned(16)));

// =====================================
// SETTINGS
// =====================================

#define LOBBY_TIME 15.0f
#define ROUND_TIME 90.0f
#define RESULT_TIME 5.0f
#define PLAYER_SPEED 3.8f
#define BOT_COUNT 5

typedef struct {
    unsigned int color;
    float x, y, z;
} Vertex;

typedef struct {
    float x, z, angle;
    unsigned int shirt;
} Person;

// =====================================
// PLAYER
// =====================================

Person player = {
    0, 5, 0,
    RGB(35, 100, 220)
};

// =====================================
// BOTS
// =====================================

Person bots[BOT_COUNT] = {
    {-5, -5, 0, RGB(220, 50, 50)},
    {5, -5, 1, RGB(50, 180, 80)},
    {-5, 5, 2, RGB(140, 50, 200)},
    {5, 5, 3, RGB(240, 130, 40)},
    {0, -6, 4, RGB(230, 230, 230)}
};

// =====================================
// GAME VARIABLES
// =====================================

float camera = 0;
float clockTime = 0;
float walk = 0;

float timer = LOBBY_TIME;

float coinX = 3;
float coinZ = -3;

int state = 0;
int coins = 0;
int inventory = 0;

// 0 = Main Menu
// 1 = Lobby
// 2 = Round
// 3 = Results

// =====================================
// LIGHTING
// =====================================

unsigned int shade(unsigned int color, float k) {

    int r = (int)((color & 255) * k);
    int g = (int)(((color >> 8) & 255) * k);
    int b = (int)(((color >> 16) & 255) * k);

    return RGB(r, g, b);
}

// =====================================
// 3D CUBE ENGINE
// =====================================

void cube(
    float x, float y, float z,
    float w, float h, float d,
    unsigned int color
) {

    float a = x - w / 2;
    float b = x + w / 2;

    float c = y - h / 2;
    float e = y + h / 2;

    float f = z - d / 2;
    float g = z + d / 2;

    float points[8][3] = {
        {a,c,f},
        {b,c,f},
        {b,e,f},
        {a,e,f},
        {a,c,g},
        {b,c,g},
        {b,e,g},
        {a,e,g}
    };

    static const int indices[36] = {
        0,1,2, 0,2,3,
        5,4,7, 5,7,6,
        4,0,3, 4,3,7,
        1,5,6, 1,6,2,
        3,2,6, 3,6,7,
        4,5,1, 4,1,0
    };

    static const float light[6] = {
        0.80f,
        0.95f,
        0.65f,
        0.85f,
        1.00f,
        0.50f
    };

    Vertex *v = sceGuGetMemory(
        sizeof(Vertex) * 36
    );

    for(int i = 0; i < 36; i++) {

        int p = indices[i];

        v[i].color = shade(
            color,
            light[i / 6]
        );

        v[i].x = points[p][0];
        v[i].y = points[p][1];
        v[i].z = points[p][2];
    }

    sceGumDrawArray(
        GU_TRIANGLES,
        GU_COLOR_8888 |
        GU_VERTEX_32BITF |
        GU_TRANSFORM_3D,
        36,
        0,
        v
    );
}

// =====================================
// ANIMATED LIMBS
// =====================================

void limb(
    float x,
    float y,
    float w,
    float h,
    float d,
    float angle,
    unsigned int color
) {

    sceGumPushMatrix();

    ScePspFVector3 pos = {
        x, y, 0
    };

    sceGumTranslate(&pos);
    sceGumRotateX(angle);

    cube(
        0, -h / 2, 0,
        w, h, d,
        color
    );

    sceGumPopMatrix();
}

// =====================================
// CHARACTER MODEL
// =====================================

void person(
    Person p,
    float phase,
    float moving
) {

    sceGumPushMatrix();

    ScePspFVector3 pos = {
        p.x, 0, p.z
    };

    sceGumTranslate(&pos);
    sceGumRotateY(p.angle);

    unsigned int skin = RGB(245, 200, 155);
    unsigned int pants = RGB(40, 55, 75);

    float swing =
        sinf(phase) * 0.55f * moving;

    // Head without hair

    cube(
        0, 1.92f, 0,
        0.58f, 0.58f, 0.58f,
        skin
    );

    // Left eye

    cube(
        -0.12f, 1.98f, 0.296f,
        0.065f, 0.085f, 0.015f,
        RGB(20, 20, 20)
    );

    // Right eye

    cube(
        0.12f, 1.98f, 0.296f,
        0.065f, 0.085f, 0.015f,
        RGB(20, 20, 20)
    );

    // Mouth

    cube(
        0, 1.79f, 0.296f,
        0.19f, 0.035f, 0.015f,
        RGB(65, 35, 25)
    );

    // Torso

    cube(
        0, 1.22f, 0,
        0.72f, 0.8f, 0.4f,
        p.shirt
    );

    // Shirt detail

    cube(
        0, 1.35f, 0.205f,
        0.22f, 0.25f, 0.015f,
        RGB(240, 240, 240)
    );

    // Left arm

    limb(
        -0.51f, 1.6f,
        0.27f, 0.78f, 0.3f,
        swing,
        skin
    );

    // Right arm

    limb(
        0.51f, 1.6f,
        0.27f, 0.78f, 0.3f,
        -swing,
        skin
    );

    // Left leg

    limb(
        -0.18f, 0.82f,
        0.33f, 0.82f, 0.35f,
        -swing,
        pants
    );

    // Right leg

    limb(
        0.18f, 0.82f,
        0.33f, 0.82f, 0.35f,
        swing,
        pants
    );

    sceGumPopMatrix();
}

// =====================================
// TREES
// =====================================

void tree(float x, float z) {

    cube(
        x, 1.2f, z,
        0.5f, 2.4f, 0.5f,
        RGB(100, 65, 35)
    );

    cube(
        x, 2.7f, z,
        2.1f, 1.5f, 2.1f,
        RGB(45, 130, 45)
    );

    cube(
        x, 3.6f, z,
        1.5f, 0.8f, 1.5f,
        RGB(65, 160, 55)
    );
}

// =====================================
// BENCHES
// =====================================

void bench(float x, float z) {

    cube(
        x, 0.55f, z,
        2, 0.15f, 0.65f,
        RGB(130, 80, 40)
    );

    cube(
        x, 1.05f, z - 0.3f,
        2, 0.65f, 0.12f,
        RGB(130, 80, 40)
    );

    cube(
        x - 0.7f, 0.25f, z,
        0.15f, 0.5f, 0.5f,
        RGB(60, 60, 60)
    );

    cube(
        x + 0.7f, 0.25f, z,
        0.15f, 0.5f, 0.5f,
        RGB(60, 60, 60)
    );
}

// =====================================
// WOODEN HOUSES
// =====================================

void house(float x, float z) {

    // Walls

    cube(
        x, 1.7f, z,
        4, 3.4f, 3,
        RGB(145, 100, 60)
    );

    // Roof

    cube(
        x, 3.5f, z,
        4.4f, 0.35f, 3.4f,
        RGB(80, 45, 30)
    );

    cube(
        x, 3.8f, z,
        3.5f, 0.3f, 2.7f,
        RGB(100, 55, 35)
    );

    cube(
        x, 4.1f, z,
        2.5f, 0.3f, 2,
        RGB(100, 55, 35)
    );

    // Door

    cube(
        x, 0.95f, z + 1.52f,
        0.9f, 1.9f, 0.1f,
        RGB(65, 40, 25)
    );

    // Windows

    for(int i = -1; i <= 1; i += 2) {

        cube(
            x + i * 1.2f,
            2,
            z + 1.53f,
            0.8f,
            0.8f,
            0.08f,
            RGB(120, 195, 230)
        );
    }

    // Wooden details

    for(int i = 0; i < 8; i++) {

        cube(
            x,
            0.2f + i * 0.4f,
            z + 1.51f,
            4,
            0.025f,
            0.03f,
            RGB(95, 65, 40)
        );
    }
}

// =====================================
// FOUNTAIN
// =====================================

void fountain(void) {

    // Foundation

    cube(
        0, 0.15f, 0,
        3.6f, 0.3f, 3.6f,
        RGB(170, 170, 170)
    );

    // Water

    cube(
        0, 0.32f, 0,
        3.2f, 0.1f, 3.2f,
        RGB(40, 160, 220)
    );

    // Borders

    for(int i = -1; i <= 1; i += 2) {

        cube(
            0, 0.45f, i * 1.7f,
            3.6f, 0.6f, 0.25f,
            RGB(190, 190, 190)
        );

        cube(
            i * 1.7f, 0.45f, 0,
            0.25f, 0.6f, 3.6f,
            RGB(190, 190, 190)
        );
    }

    // Center

    cube(
        0, 0.9f, 0,
        0.5f, 1.6f, 0.5f,
        RGB(200, 200, 200)
    );

    cube(
        0, 1.65f, 0,
        1.4f, 0.2f, 1.4f,
        RGB(180, 180, 180)
    );

    // Animated water

    for(int i = 0; i < 16; i++) {

        float a = i * 0.3927f;

        float t = fmodf(
            clockTime + i * 0.06f,
            1.0f
        );

        cube(
            cosf(a) * t,
            1.8f + 1.5f * t - 2.3f * t * t,
            sinf(a) * t,
            0.07f,
            0.16f,
            0.07f,
            RGB(100, 210, 255)
        );
    }
}

// =====================================
// FLOOR
// =====================================

void floorTiles(
    int size,
    unsigned int color
) {

    for(int x = -size; x < size; x += 2) {

        for(int z = -size; z < size; z += 2) {

            cube(
                x + 1.0f,
                -0.15f,
                z + 1.0f,
                2.0f,
                0.3f,
                2.0f,
                color
            );
        }
    }
}

// =====================================
// LOBBY
// =====================================

void lobby(void) {

    // Ground

    floorTiles(14, RGB(75, 145, 60));

    // Stone paths

    for(int i = -10; i < 10; i += 2) {

        cube(
            i + 1.0f,
            0.025f,
            0,
            2,
            0.05f,
            4,
            RGB(175, 175, 170)
        );

        if(i < -2 || i >= 2) {

            cube(
                0,
                0.025f,
                i + 1.0f,
                4,
                0.05f,
                2,
                RGB(175, 175, 170)
            );
        }
    }

    fountain();

    // Houses

    house(-6, -8);
    house(6, -8);
    house(-6, 8);

    // Trees

    tree(-9, -5);
    tree(9, -5);
    tree(-9, 5);
    tree(9, 5);

    // Benches

    bench(-5, 3);
    bench(5, 3);

    // Fences

    for(int i = -10; i <= 10; i += 2) {

        cube(
            i, 0.8f, -11,
            0.2f, 1.6f, 0.2f,
            RGB(115, 75, 40)
        );

        cube(
            i, 0.8f, 11,
            0.2f, 1.6f, 0.2f,
            RGB(115, 75, 40)
        );
    }

    cube(
        0, 0.8f, -11,
        21, 0.15f, 0.15f,
        RGB(115, 75, 40)
    );

    cube(
        0, 0.8f, 11,
        21, 0.15f, 0.15f,
        RGB(115, 75, 40)
    );
}

// =====================================
// OFFICE MAP
// =====================================

void office(void) {

    // Floor

    floorTiles(10, RGB(145, 145, 145));

    // Walls

    for(int i = -1; i <= 1; i += 2) {

        cube(
            0, 1.5f, i * 10,
            20, 3, 0.3f,
            RGB(210, 205, 190)
        );

        cube(
            i * 10, 1.5f, 0,
            0.3f, 3, 20,
            RGB(210, 205, 190)
        );
    }

    // Tables

    for(int i = -6; i <= 6; i += 4) {

        cube(
            i, 0.85f, -5,
            2.5f, 0.15f, 1.2f,
            RGB(120, 80, 45)
        );

        cube(
            i - 1, 0.4f, -5,
            0.15f, 0.8f, 1,
            RGB(75, 75, 75)
        );

        cube(
            i + 1, 0.4f, -5,
            0.15f, 0.8f, 1,
            RGB(75, 75, 75)
        );

        // Computer

        cube(
            i, 1.35f, -5.3f,
            0.8f, 0.6f, 0.15f,
            RGB(30, 30, 30)
        );

        cube(
            i, 1.35f, -5.2f,
            0.65f, 0.45f, 0.02f,
            RGB(80, 150, 210)
        );

        // Chair

        cube(
            i, 0.5f, -3.5f,
            0.6f, 0.1f, 0.6f,
            RGB(45, 45, 45)
        );

        cube(
            i, 0.85f, -3.2f,
            0.6f, 0.7f, 0.12f,
            RGB(45, 45, 45)
        );
    }
}

// =====================================
// MAP LIMITS
// =====================================

float clampPosition(float x) {

    if(x < -9.0f) return -9.0f;
    if(x > 9.0f) return 9.0f;

    return x;
}

// =====================================
// GUI RECTANGLES
// =====================================

void rect(
    int x,
    int y,
    int w,
    int h,
    unsigned int color
) {

    Vertex *v = sceGuGetMemory(
        sizeof(Vertex) * 2
    );

    v[0].color = color;
    v[0].x = x;
    v[0].y = y;
    v[0].z = 0;

    v[1].color = color;
    v[1].x = x + w;
    v[1].y = y + h;
    v[1].z = 0;

    sceGuDrawArray(
        GU_SPRITES,
        GU_COLOR_8888 |
        GU_VERTEX_32BITF |
        GU_TRANSFORM_2D,
        2,
        0,
        v
    );
}

// =====================================
// GRAPHICAL INTERFACE
// =====================================

void panels(void) {

    sceGuDisable(GU_DEPTH_TEST);

    unsigned int dark = RGB(30, 35, 45);
    unsigned int green = RGB(40, 150, 85);
    unsigned int gold = RGB(255, 200, 40);
    unsigned int blue = RGB(55, 115, 200);

    if(state == 0) {

        // Main menu

        rect(108, 76, 264, 120, RGB(15, 18, 25));
        rect(112, 80, 256, 112, dark);

        // Top decoration

        rect(112, 80, 256, 4, blue);

        // Play button

        rect(168, 144, 144, 32, green);

    } else {

        // Timer panel

        rect(128, 4, 224, 34, dark);
        rect(128, 35, 224, 3, blue);

        // Coin panel

        rect(384, 4, 92, 24, dark);
        rect(388, 10, 12, 12, gold);

        // Inventory button

        rect(4, 96, 108, 32, dark);
        rect(4, 96, 4, 32, blue);

        if(state == 3) {

            rect(108, 96, 264, 80, dark);
            rect(108, 96, 264, 4, green);
        }
    }

    // Inventory window

    if(inventory) {

        rect(116, 52, 248, 160, RGB(15, 18, 25));
        rect(120, 56, 240, 152, dark);

        rect(120, 56, 240, 4, blue);

        rect(
            136, 104,
            208, 40,
            RGB(65, 75, 90)
        );

        // Outfit icon

        rect(144, 112, 24, 24, player.shirt);
    }

    sceGuEnable(GU_DEPTH_TEST);
}

// =====================================
// GUI TEXT
// =====================================

void textUI(int offset) {

    pspDebugScreenSetOffset(offset);

    pspDebugScreenSetTextColor(
        0xffffffff
    );

    pspDebugScreenSetBackColor(
        RGB(30, 35, 45)
    );

    // MAIN MENU

    if(state == 0) {

        pspDebugScreenSetXY(28, 12);
        pspDebugScreenPrintf("MM2 OFFLINE");

        pspDebugScreenSetXY(29, 15);
        pspDebugScreenPrintf("VERSION 0.4");

        pspDebugScreenSetBackColor(
            RGB(40, 150, 85)
        );

        pspDebugScreenSetXY(30, 19);
        pspDebugScreenPrintf("X - PLAY");

        pspDebugScreenSetBackColor(
            RGB(30, 35, 45)
        );

        return;
    }

    // LOBBY TIMER

    if(state == 1) {

        pspDebugScreenSetXY(28, 1);

        pspDebugScreenPrintf(
            "INTERMISSION"
        );

        pspDebugScreenSetXY(32, 3);

        pspDebugScreenPrintf(
            "00:%02d",
            (int)ceilf(timer)
        );
    }

    // ROUND TIMER

    if(state == 2) {

        int remaining = (int)ceilf(timer);

        pspDebugScreenSetXY(29, 1);

        pspDebugScreenPrintf(
            "ROUND TIME"
        );

        pspDebugScreenSetXY(32, 3);

        pspDebugScreenPrintf(
            "%02d:%02d",
            remaining / 60,
            remaining % 60
        );
    }

    // RESULTS

    if(state == 3) {

        pspDebugScreenSetXY(27, 14);

        pspDebugScreenPrintf(
            "ROUND COMPLETE"
        );

        pspDebugScreenSetXY(28, 17);

        pspDebugScreenPrintf(
            "COINS: %d",
            coins
        );
    }

    // COINS

    pspDebugScreenSetXY(58, 1);

    pspDebugScreenPrintf(
        "%d",
        coins
    );

    // INVENTORY BUTTON

    pspDebugScreenSetXY(2, 13);

    pspDebugScreenPrintf(
        "INVENTORY []"
    );

    // INVENTORY WINDOW

    if(inventory) {

        pspDebugScreenSetXY(28, 9);

        pspDebugScreenPrintf(
            "MY INVENTORY"
        );

        pspDebugScreenSetBackColor(
            RGB(65, 75, 90)
        );

        pspDebugScreenSetXY(26, 15);

        pspDebugScreenPrintf(
            "Classic Outfit"
        );

        pspDebugScreenSetBackColor(
            RGB(30, 35, 45)
        );

        pspDebugScreenSetXY(29, 22);

        pspDebugScreenPrintf(
            "[] - CLOSE"
        );
    }
}

// =====================================
// GAME STATES
// =====================================

void updateGame(float dt) {

    if(state == 0) return;

    timer -= dt;

    if(timer < 0) {
        timer = 0;
    }

    // Lobby to round

    if(state == 1 && timer <= 0) {

        state = 2;
        timer = ROUND_TIME;

        player.x = 0;
        player.z = 5;

        inventory = 0;

        coinX = 3;
        coinZ = -3;
    }

    // Round to results

    else if(state == 2 && timer <= 0) {

        state = 3;
        timer = RESULT_TIME;

        inventory = 0;
    }

    // Results to lobby

    else if(state == 3 && timer <= 0) {

        state = 1;
        timer = LOBBY_TIME;

        player.x = 0;
        player.z = 5;

        inventory = 0;
    }
}

// =====================================
// COIN SYSTEM
// =====================================

void updateCoins(void) {

    if(state != 2) return;

    float x = player.x - coinX;
    float z = player.z - coinZ;

    if(x * x + z * z < 0.6f) {

        coins++;

        coinX = sinf(clockTime * 3) * 7;
        coinZ = cosf(clockTime * 5) * 7;
    }
}

// =====================================
// BOT MOVEMENT
// =====================================

void updateBots(float dt) {

    for(int i = 0; i < BOT_COUNT; i++) {

        bots[i].angle +=
            0.4f * (i + 1) * dt;

        bots[i].x = clampPosition(
            bots[i].x +
            sinf(bots[i].angle) *
            1.5f * dt
        );

        bots[i].z = clampPosition(
            bots[i].z +
            cosf(bots[i].angle) *
            1.5f * dt
        );
    }
}

// =====================================
// MAIN GAME
// =====================================

int main(void) {

    pspDebugScreenInit();

    sceGuInit();

    sceGuStart(GU_DIRECT, list);

    sceGuDrawBuffer(
        GU_PSM_8888,
        (void*)0,
        512
    );

    sceGuDispBuffer(
        480,
        272,
        (void*)0x88000,
        512
    );

    sceGuDepthBuffer(
        (void*)0x110000,
        512
    );

    sceGuOffset(
        2048 - 240,
        2048 - 136
    );

    sceGuViewport(
        2048,
        2048,
        480,
        272
    );

    sceGuDepthRange(65535, 0);

    sceGuDepthFunc(GU_GEQUAL);

    sceGuEnable(GU_DEPTH_TEST);

    sceGuScissor(0, 0, 480, 272);

    sceGuEnable(GU_SCISSOR_TEST);

    sceGuEnable(GU_CLIP_PLANES);

    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);

    sceGuFinish();
    sceGuSync(0, 0);

    sceDisplayWaitVblankStart();

    sceGuDisplay(GU_TRUE);

    sceCtrlSetSamplingCycle(0);

    sceCtrlSetSamplingMode(
        PSP_CTRL_MODE_ANALOG
    );

    SceCtrlData pad;

    unsigned int previous = 0;

    unsigned long long last =
        sceKernelGetSystemTimeWide();

    int offset = 0;

    // =================================
    // GAME LOOP
    // =================================

    while(1) {

        unsigned long long now =
            sceKernelGetSystemTimeWide();

        float dt = fminf(
            0.1f,
            (now - last) / 1000000.0f
        );

        last = now;

        clockTime += dt;

        sceCtrlReadBufferPositive(
            &pad,
            1
        );

        unsigned int pressed =
            pad.Buttons & ~previous;

        previous = pad.Buttons;

        // EXIT

        if(pressed & PSP_CTRL_START) {
            break;
        }

        // PLAY BUTTON

        if(
            state == 0 &&
            (pressed & PSP_CTRL_CROSS)
        ) {

            state = 1;

            timer = LOBBY_TIME;

            inventory = 0;
        }

        // INVENTORY

        if(
            (state == 1 || state == 2) &&
            (pressed & PSP_CTRL_SQUARE)
        ) {

            inventory = !inventory;
        }

        updateGame(dt);

        // CAMERA

        if(state != 0 && !inventory) {

            if(pad.Buttons & PSP_CTRL_LEFT) {
                camera -= 2.0f * dt;
            }

            if(pad.Buttons & PSP_CTRL_RIGHT) {
                camera += 2.0f * dt;
            }
        }

        // ANALOG STICK

        float mx =
            (pad.Lx - 128) / 128.0f;

        float mz =
            (128 - pad.Ly) / 128.0f;

        if(fabsf(mx) < 0.15f) mx = 0;
        if(fabsf(mz) < 0.15f) mz = 0;

        float dx =
            mx * cosf(camera) -
            mz * sinf(camera);

        float dz =
            -mx * sinf(camera) -
            mz * cosf(camera);

        int moving =
            (mx != 0 || mz != 0) &&
            (state == 1 || state == 2) &&
            !inventory;

        // PLAYER MOVEMENT

        if(moving) {

            float nx = clampPosition(
                player.x +
                dx * PLAYER_SPEED * dt
            );

            float nz = clampPosition(
                player.z +
                dz * PLAYER_SPEED * dt
            );

            // Fountain collision

            if(
                state == 2 ||
                fabsf(nx) > 2.1f ||
                fabsf(nz) > 2.1f
            ) {

                player.x = nx;
                player.z = nz;
            }

            player.angle = atan2f(dx, dz);

            walk += 10.0f * dt;
        }

        updateCoins();

        updateBots(dt);

        // =================================
        // DRAW FRAME
        // =================================

        sceGuStart(GU_DIRECT, list);

        sceGuClearColor(
            RGB(145, 195, 235)
        );

        sceGuClearDepth(0);

        sceGuClear(
            GU_COLOR_BUFFER_BIT |
            GU_DEPTH_BUFFER_BIT
        );

        // PROJECTION

        sceGumMatrixMode(
            GU_PROJECTION
        );

        sceGumLoadIdentity();

        sceGumPerspective(
            65.0f,
            480.0f / 272.0f,
            0.1f,
            100.0f
        );

        // CAMERA

        sceGumMatrixMode(GU_VIEW);

        sceGumLoadIdentity();

        ScePspFVector3 eye = {

            player.x +
            sinf(camera) * 4.5f,

            3.5f,

            player.z +
            cosf(camera) * 4.5f
        };

        ScePspFVector3 target = {
            player.x,
            1.2f,
            player.z
        };

        ScePspFVector3 up = {
            0, 1, 0
        };

        sceGumLookAt(
            &eye,
            &target,
            &up
        );

        sceGumMatrixMode(GU_MODEL);

        sceGumLoadIdentity();

        // MAP

        if(state == 0 || state == 1) {

            lobby();

        } else {

            office();
        }

        // COIN MODEL

        if(state == 2) {

            cube(
                coinX,
                0.65f +
                sinf(clockTime * 3) * 0.1f,
                coinZ,
                0.4f,
                0.4f,
                0.12f,
                RGB(255, 210, 30)
            );
        }

        // PLAYER MODEL

        person(
            player,
            walk,
            moving
        );

        // BOT MODELS

        for(int i = 0; i < BOT_COUNT; i++) {

            person(
                bots[i],
                clockTime * 8 + i,
                1
            );
        }

        // GRAPHICAL GUI

        panels();

        sceGuFinish();

        sceGuSync(0, 0);

        // GUI TEXT

        textUI(offset);

        sceKernelDcacheWritebackAll();

        sceDisplayWaitVblankStart();

        sceGuSwapBuffers();

        offset = offset ? 0 : 0x88000;
    }

    // =================================
    // EXIT GAME
    // =================================

    sceGuTerm();

    sceKernelExitGame();

    return 0;
}
