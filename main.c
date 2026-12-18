// MM2 OFFLINE 0.4
// RUSSIAN GUI UPDATE

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>
#include <stdio.h>

PSP_MODULE_INFO("MM2 Offline 0.4", 0, 0, 4);

PSP_MAIN_THREAD_ATTR(
    THREAD_ATTR_USER | THREAD_ATTR_VFPU
);

#define RGB(r,g,b) \
    (0xff000000u | ((b)<<16) | ((g)<<8) | (r))

// =====================================
// GAME SETTINGS
// =====================================

#define LOBBY_TIME 15.0f
#define ROUND_TIME 90.0f
#define RESULT_TIME 5.0f
#define PLAYER_SPEED 3.8f
#define BOT_COUNT 5

static unsigned int list[262144]
    __attribute__((aligned(16)));

typedef struct {
    unsigned int c;
    float x,y,z;
} V;

typedef struct {
    float x,z,a;
    unsigned int shirt;
} Person;

// =====================================
// PLAYER
// =====================================

Person player = {
    0,5,0,
    RGB(35,100,220)
};

// =====================================
// NPC
// =====================================

Person bots[BOT_COUNT] = {
    {-5,-5,0,RGB(220,50,50)},
    {5,-5,1,RGB(50,180,80)},
    {-5,5,2,RGB(140,50,200)},
    {5,5,3,RGB(240,130,40)},
    {0,-6,4,RGB(230,230,230)}
};

// =====================================
// VARIABLES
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

// =====================================
// LIGHTING
// =====================================

unsigned int shade(unsigned int c, float k) {

    return RGB(
        (int)((c & 255) * k),
        (int)(((c >> 8) & 255) * k),
        (int)(((c >> 16) & 255) * k)
    );
}

// =====================================
// 3D ENGINE
// =====================================

void cube(
    float x,
    float y,
    float z,
    float w,
    float h,
    float d,
    unsigned int c
) {

    float a = x - w / 2;
    float b = x + w / 2;
    float l = y - h / 2;
    float t = y + h / 2;
    float f = z - d / 2;
    float g = z + d / 2;

    float p[8][3] = {
        {a,l,f},
        {b,l,f},
        {b,t,f},
        {a,t,f},
        {a,l,g},
        {b,l,g},
        {b,t,g},
        {a,t,g}
    };

    static const int idx[36] = {
        0,1,2,0,2,3,
        5,4,7,5,7,6,
        4,0,3,4,3,7,
        1,5,6,1,6,2,
        3,2,6,3,6,7,
        4,5,1,4,1,0
    };

    static const float light[6] = {
        0.8f,
        0.95f,
        0.65f,
        0.85f,
        1.0f,
        0.5f
    };

    V *v = sceGuGetMemory(sizeof(V) * 36);

    for(int i = 0; i < 36; i++) {

        int j = idx[i];

        v[i] = (V){
            shade(c, light[i / 6]),
            p[j][0],
            p[j][1],
            p[j][2]
        };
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
// LIMB ANIMATION
// =====================================

void limb(
    float x,
    float y,
    float w,
    float h,
    float d,
    float a,
    unsigned int c
) {

    sceGumPushMatrix();

    ScePspFVector3 p = {x,y,0};

    sceGumTranslate(&p);
    sceGumRotateX(a);

    cube(0,-h/2,0,w,h,d,c);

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
        p.x,0,p.z
    };

    sceGumTranslate(&pos);
    sceGumRotateY(p.a);

    unsigned int skin = RGB(245,200,155);
    unsigned int pants = RGB(40,55,75);

    float s = sinf(phase) * 0.55f * moving;

    // Head without hair

    cube(
        0,1.92f,0,
        0.58f,0.58f,0.58f,
        skin
    );

    // Eyes

    cube(
        -0.12f,1.98f,0.296f,
        0.065f,0.085f,0.015f,
        RGB(20,20,20)
    );

    cube(
        0.12f,1.98f,0.296f,
        0.065f,0.085f,0.015f,
        RGB(20,20,20)
    );

    // Mouth

    cube(
        0,1.79f,0.296f,
        0.19f,0.035f,0.015f,
        RGB(65,35,25)
    );

    // Torso

    cube(
        0,1.22f,0,
        0.72f,0.8f,0.4f,
        p.shirt
    );

    // Shirt detail

    cube(
        0,1.35f,0.205f,
        0.22f,0.25f,0.015f,
        RGB(240,240,240)
    );

    // Arms

    limb(
        -0.51f,1.6f,
        0.27f,0.78f,0.3f,
        s,skin
    );

    limb(
        0.51f,1.6f,
        0.27f,0.78f,0.3f,
        -s,skin
    );

    // Legs

    limb(
        -0.18f,0.82f,
        0.33f,0.82f,0.35f,
        -s,pants
    );

    limb(
        0.18f,0.82f,
        0.33f,0.82f,0.35f,
        s,pants
    );

    sceGumPopMatrix();
}

// =====================================
// TREES
// =====================================

void tree(float x, float z) {

    cube(
        x,1.2f,z,
        0.5f,2.4f,0.5f,
        RGB(100,65,35)
    );

    cube(
        x,2.7f,z,
        2.1f,1.5f,2.1f,
        RGB(45,130,45)
    );

    cube(
        x,3.6f,z,
        1.5f,0.8f,1.5f,
        RGB(65,160,55)
    );
}

// =====================================
// BENCHES
// =====================================

void bench(float x, float z) {

    cube(
        x,0.55f,z,
        2,0.15f,0.65f,
        RGB(130,80,40)
    );

    cube(
        x,1.05f,z-0.3f,
        2,0.65f,0.12f,
        RGB(130,80,40)
    );

    cube(
        x-0.7f,0.25f,z,
        0.15f,0.5f,0.5f,
        RGB(60,60,60)
    );

    cube(
        x+0.7f,0.25f,z,
        0.15f,0.5f,0.5f,
        RGB(60,60,60)
    );
}

// =====================================
// HOUSES
// =====================================

void house(float x, float z) {

    // Walls

    cube(
        x,1.7f,z,
        4,3.4f,3,
        RGB(145,100,60)
    );

    // Roof

    cube(
        x,3.5f,z,
        4.4f,0.35f,3.4f,
        RGB(80,45,30)
    );

    cube(
        x,3.8f,z,
        3.5f,0.3f,2.7f,
        RGB(100,55,35)
    );

    cube(
        x,4.1f,z,
        2.5f,0.3f,2,
        RGB(100,55,35)
    );

    // Door

    cube(
        x,0.95f,z+1.52f,
        0.9f,1.9f,0.1f,
        RGB(65,40,25)
    );

    // Windows

    for(int i = -1; i <= 1; i += 2) {

        cube(
            x+i*1.2f,
            2,
            z+1.53f,
            0.8f,
            0.8f,
            0.08f,
            RGB(120,195,230)
        );
    }

    // Wood details

    for(int i = 0; i < 8; i++) {

        cube(
            x,
            0.2f+i*0.4f,
            z+1.51f,
            4,
            0.025f,
            0.03f,
            RGB(95,65,40)
        );
    }
}

// =====================================
// FOUNTAIN
// =====================================

void fountain(void) {

    cube(
        0,0.15f,0,
        3.6f,0.3f,3.6f,
        RGB(170,170,170)
    );

    cube(
        0,0.32f,0,
        3.2f,0.1f,3.2f,
        RGB(40,160,220)
    );

    for(int i = -1; i <= 1; i += 2) {

        cube(
            0,0.45f,i*1.7f,
            3.6f,0.6f,0.25f,
            RGB(190,190,190)
        );

        cube(
            i*1.7f,0.45f,0,
            0.25f,0.6f,3.6f,
            RGB(190,190,190)
        );
    }

    cube(
        0,0.9f,0,
        0.5f,1.6f,0.5f,
        RGB(200,200,200)
    );

    cube(
        0,1.65f,0,
        1.4f,0.2f,1.4f,
        RGB(180,180,180)
    );

    // Animated water particles

    for(int i = 0; i < 16; i++) {

        float a = i * 0.3927f;

        float t = fmodf(
            clockTime + i * 0.06f,
            1.0f
        );

        cube(
            cosf(a)*t,
            1.8f+1.5f*t-2.3f*t*t,
            sinf(a)*t,
            0.07f,
            0.16f,
            0.07f,
            RGB(100,210,255)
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
                x+1.0f,
                -0.15f,
                z+1.0f,
                2,
                0.3f,
                2,
                color
            );
        }
    }
}

// =====================================
// LOBBY
// =====================================

void lobby(void) {

    // Grass

    floorTiles(
        14,
        RGB(75,145,60)
    );

    // Stone paths

    for(int i = -10; i < 10; i += 2) {

        cube(
            i+1.0f,
            0.025f,
            0,
            2,
            0.05f,
            4,
            RGB(175,175,170)
        );

        if(i < -2 || i >= 2) {

            cube(
                0,
                0.025f,
                i+1.0f,
                4,
                0.05f,
                2,
                RGB(175,175,170)
            );
        }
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

    // Fence

    for(int i = -10; i <= 10; i += 2) {

        cube(
            i,0.8f,-11,
            0.2f,1.6f,0.2f,
            RGB(115,75,40)
        );

        cube(
            i,0.8f,11,
            0.2f,1.6f,0.2f,
            RGB(115,75,40)
        );
    }

    cube(
        0,0.8f,-11,
        21,0.15f,0.15f,
        RGB(115,75,40)
    );

    cube(
        0,0.8f,11,
        21,0.15f,0.15f,
        RGB(115,75,40)
    );
}

// =====================================
// OFFICE MAP
// =====================================

void office(void) {

    floorTiles(
        10,
        RGB(145,145,145)
    );

    // Walls

    for(int i = -1; i <= 1; i += 2) {

        cube(
            0,1.5f,i*10,
            20,3,0.3f,
            RGB(210,205,190)
        );

        cube(
            i*10,1.5f,0,
            0.3f,3,20,
            RGB(210,205,190)
        );
    }

    // Furniture

    for(int i = -6; i <= 6; i += 4) {

        // Table

        cube(
            i,0.85f,-5,
            2.5f,0.15f,1.2f,
            RGB(120,80,45)
        );

        cube(
            i-1,0.4f,-5,
            0.15f,0.8f,1,
            RGB(75,75,75)
        );

        cube(
            i+1,0.4f,-5,
            0.15f,0.8f,1,
            RGB(75,75,75)
        );

        // Monitor

        cube(
            i,1.35f,-5.3f,
            0.8f,0.6f,0.15f,
            RGB(30,30,30)
        );

        cube(
            i,1.35f,-5.2f,
            0.65f,0.45f,0.02f,
            RGB(80,150,210)
        );

        // Chair

        cube(
            i,0.5f,-3.5f,
            0.6f,0.1f,0.6f,
            RGB(45,45,45)
        );

        cube(
            i,0.85f,-3.2f,
            0.6f,0.7f,0.12f,
            RGB(45,45,45)
        );
    }
}

// =====================================
// MAP LIMITS
// =====================================

float clampPosition(float x) {

    return fmaxf(
        -9.0f,
        fminf(9.0f,x)
    );
}

// =====================================
// CUSTOM RUSSIAN FONT 5x7
// =====================================

static const unsigned char font5[44][7] = {

    // Numbers 0-9

    {14,17,19,21,25,17,14},
    {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},
    {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},
    {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},

    // Symbols

    {0,4,4,0,4,4,0},
    {0,0,0,0,0,6,6},

    // Russian letters А-Я

    {14,17,17,31,17,17,17},
    {31,16,16,30,17,17,30},
    {30,17,17,30,17,17,30},
    {31,16,16,16,16,16,16},
    {14,10,10,10,10,31,17},
    {31,16,16,30,16,16,31},
    {21,21,21,14,21,21,21},
    {14,17,1,6,1,17,14},
    {17,17,19,21,25,17,17},
    {10,4,17,19,21,25,17},
    {17,18,20,24,20,18,17},
    {7,9,9,9,9,9,17},
    {17,27,21,21,17,17,17},
    {17,17,17,31,17,17,17},
    {14,17,17,17,17,17,14},
    {31,17,17,17,17,17,17},
    {30,17,17,30,16,16,16},
    {14,17,16,16,16,17,14},
    {31,4,4,4,4,4,4},
    {17,17,17,15,1,1,14},
    {4,14,21,21,14,4,4},
    {17,17,10,4,10,17,17},
    {18,18,18,18,18,31,1},
    {17,17,17,15,1,1,1},
    {21,21,21,21,21,21,31},
    {21,21,21,21,21,31,1},
    {24,8,8,14,9,9,14},
    {17,17,17,29,21,21,29},
    {16,16,16,30,17,17,30},
    {14,17,1,7,1,17,14},
    {18,21,21,29,21,21,18},
    {15,17,17,15,5,9,17}
};

// =====================================
// GUI ENGINE
// =====================================

typedef struct {

    unsigned int c;

    float x,y,z;

} UiPoint;

static UiPoint *ui;

static int used;

static void box(
    int x,
    int y,
    int w,
    int h,
    unsigned int c
) {

    if(used + 2 > 4096) return;

    ui[used++] = (UiPoint){
        c,x,y,0
    };

    ui[used++] = (UiPoint){
        c,x+w,y+h,0
    };
}

// =====================================
// TEXT ENGINE
// =====================================

static void label(
    int cx,
    int y,
    int k,
    unsigned int c,
    const char *s
) {

    const unsigned char *p =
        (const unsigned char *)s;

    int n = 0;

    for(int i = 0; p[i]; i++) {

        if((p[i] & 192) != 128) {
            n++;
        }
    }

    int x = cx - (6*n-1)*k/2;

    while(*p) {

        int id = -1;

        unsigned char ch = *p++;

        if(ch >= '0' && ch <= '9') {

            id = ch - '0';

        } else if(ch == ':') {

            id = 10;

        } else if(ch == '.') {

            id = 11;

        } else if(
            ch == 0xD0 &&
            *p >= 0x90 &&
            *p <= 0xAF
        ) {

            id = 12 + (*p++ - 0x90);
        }

        if(id >= 0) {

            for(int r = 0; r < 7; r++) {

                int bits = font5[id][r];

                for(int j = 0; j < 5;) {

                    if(!(bits & (16 >> j))) {

                        j++;
                        continue;
                    }

                    int start = j;

                    while(
                        j < 5 &&
                        (bits & (16 >> j))
                    ) {
                        j++;
                    }

                    box(
                        x + start*k,
                        y + r*k,
                        (j-start)*k,
                        k,
                        c
                    );
                }
            }
        }

        x += 6*k;
    }
}

// =====================================
// PSP SQUARE BUTTON
// =====================================

static void squareKey(int x, int y) {

    box(
        x,y,
        14,14,
        RGB(255,145,207)
    );

    box(
        x+3,y+3,
        8,8,
        RGB(23,32,49)
    );
}

// =====================================
// ALL GUI
// =====================================

void panels(void) {

    unsigned int dark =
        RGB(23,32,49);

    unsigned int white =
        RGB(255,255,255);

    unsigned int mint =
        RGB(91,242,187);

    unsigned int gold =
        RGB(255,209,72);

    char count[24];
    char timeText[16];

    int t = (int)ceilf(timer);

    snprintf(
        timeText,
        sizeof(timeText),
        "%02d:%02d",
        t/60,
        t%60
    );

    snprintf(
        count,
        sizeof(count),
        "%d",
        coins
    );

    ui = sceGuGetMemory(
        4096 * sizeof(UiPoint)
    );

    used = 0;

    // =================================
    // MAIN MENU
    // =================================

    if(state == 0) {

        // Shadow

        box(
            108,54,
            264,170,
            RGB(9,16,27)
        );

        // Background

        box(
            108,50,
            264,170,
            dark
        );

        // Top line

        box(
            108,50,
            264,4,
            mint
        );

        // Game title

        label(
            240,69,
            5,
            white,
            "ММ2"
        );

        label(
            240,117,
            2,
            gold,
            "СОБИРАЙ МОНЕТЫ"
        );

        // Play button

        box(
            139,149,
            202,48,
            mint
        );

        label(
            240,163,
            3,
            dark,
            "Х ИГРАТЬ"
        );
    }

    // =================================
    // ROUND RESULTS
    // =================================

    else if(state == 3) {

        box(
            100,76,
            280,120,
            dark
        );

        box(
            100,76,
            280,4,
            mint
        );

        label(
            240,94,
            2,
            white,
            "РАУНД ЗАВЕРШЕН"
        );

        label(
            240,121,
            2,
            gold,
            "ВСЕГО МОНЕТ"
        );

        label(
            240,150,
            4,
            white,
            count
        );
    }

    // =================================
    // GAME INTERFACE
    // =================================

    else {

        // Timer

        box(
            148,6,
            184,57,
            dark
        );

        label(
            240,13,
            2,
            mint,
            state == 1
                ? "СТАРТ ЧЕРЕЗ"
                : "РАУНД"
        );

        label(
            240,34,
            3,
            white,
            timeText
        );

        // Coins

        box(
            364,6,
            110,30,
            dark
        );

        box(
            373,14,
            14,14,
            gold
        );

        box(
            378,17,
            4,8,
            RGB(192,123,22)
        );

        label(
            430,14,
            coins > 999999 ? 1 : 2,
            gold,
            count
        );

        // =============================
        // INVENTORY
        // =============================

        if(inventory) {

            box(
                100,76,
                280,160,
                dark
            );

            label(
                240,91,
                3,
                white,
                "ИНВЕНТАРЬ"
            );

            // Item background

            box(
                118,126,
                244,52,
                RGB(42,57,79)
            );

            // Shirt icon

            box(
                134,138,
                32,13,
                player.shirt
            );

            box(
                140,138,
                20,29,
                player.shirt
            );

            label(
                260,137,
                2,
                white,
                "ФУТБОЛКА"
            );

            label(
                260,158,
                2,
                mint,
                "НАДЕТО"
            );

            squareKey(184,198);

            label(
                252,198,
                2,
                white,
                "ЗАКРЫТЬ"
            );

        } else {

            box(
                6,234,
                148,32,
                dark
            );

            squareKey(15,243);

            label(
                92,243,
                2,
                white,
                "ИНВЕНТАРЬ"
            );
        }
    }

    // Render all GUI

    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_TEXTURE_2D);

    sceGuDrawArray(
        GU_SPRITES,
        GU_COLOR_8888 |
        GU_VERTEX_32BITF |
        GU_TRANSFORM_2D,
        used,
        0,
        ui
    );

    sceGuEnable(GU_DEPTH_TEST);
}

// =====================================
// ROUND SYSTEM
// =====================================

void updateGame(float dt) {

    if(state == 0) return;

    timer = fmaxf(
        0.0f,
        timer-dt
    );

    if(timer > 0) return;

    inventory = 0;

    // Start round

    if(state == 1) {

        state = 2;

        timer = ROUND_TIME;

        player.x = 0;
        player.z = 5;

        coinX = 3;
        coinZ = -3;
    }

    // End round

    else if(state == 2) {

        state = 3;

        timer = RESULT_TIME;
    }

    // Return to lobby

    else {

        state = 1;

        timer = LOBBY_TIME;

        player.x = 0;
        player.z = 5;
    }
}

// =====================================
// COIN SYSTEM
// =====================================

void updateCoins(void) {

    if(state != 2) return;

    float x = player.x - coinX;
    float z = player.z - coinZ;

    if(x*x + z*z < 0.6f) {

        coins++;

        coinX = sinf(clockTime*3)*7;
        coinZ = cosf(clockTime*5)*7;
    }
}

// =====================================
// BOT MOVEMENT
// =====================================

void updateBots(float dt) {

    for(int i = 0; i < BOT_COUNT; i++) {

        bots[i].a +=
            0.4f * (i+1) * dt;

        bots[i].x = clampPosition(
            bots[i].x +
            sinf(bots[i].a) *
            1.5f * dt
        );

        bots[i].z = clampPosition(
            bots[i].z +
            cosf(bots[i].a) *
            1.5f * dt
        );
    }
}

// =====================================
// PLAYER MOVEMENT
// =====================================

static int movePlayer(
    SceCtrlData pad,
    float dt
) {

    if(inventory || state == 0) {
        return 0;
    }

    // Camera rotation

    if(pad.Buttons & PSP_CTRL_LEFT) {

        camera -= 2.0f * dt;
    }

    if(pad.Buttons & PSP_CTRL_RIGHT) {

        camera += 2.0f * dt;
    }

    if(state == 3) return 0;

    // Analog stick

    float mx =
        (pad.Lx - 128) / 128.0f;

    float mz =
        (128 - pad.Ly) / 128.0f;

    if(fabsf(mx) < 0.15f) mx = 0;
    if(fabsf(mz) < 0.15f) mz = 0;

    if(mx == 0 && mz == 0) {

        return 0;
    }

    float dx =
        mx*cosf(camera) -
        mz*sinf(camera);

    float dz =
        -mx*sinf(camera) -
        mz*cosf(camera);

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

    player.a = atan2f(dx,dz);

    walk += 10.0f * dt;

    return 1;
}

// =====================================
// GRAPHICS INITIALIZATION
// =====================================

static void initGraphics(void) {

    sceGuInit();

    sceGuStart(
        GU_DIRECT,
        list
    );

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
        2048-240,
        2048-136
    );

    sceGuViewport(
        2048,
        2048,
        480,
        272
    );

    sceGuDepthRange(65535,0);

    sceGuDepthFunc(GU_GEQUAL);

    sceGuEnable(GU_DEPTH_TEST);

    sceGuScissor(
        0,0,
        480,272
    );

    sceGuEnable(GU_SCISSOR_TEST);

    sceGuEnable(GU_CLIP_PLANES);

    sceGuDisable(GU_TEXTURE_2D);

    sceGuDisable(GU_CULL_FACE);

    sceGuFinish();

    sceGuSync(0,0);

    sceDisplayWaitVblankStart();

    sceGuDisplay(GU_TRUE);
}

// =====================================
// FRAME RENDERING
// =====================================

static void drawFrame(int moving) {

    sceGuStart(
        GU_DIRECT,
        list
    );

    // Sky color

    sceGuClearColor(
        RGB(145,195,235)
    );

    sceGuClearDepth(0);

    sceGuClear(
        GU_COLOR_BUFFER_BIT |
        GU_DEPTH_BUFFER_BIT
    );

    // Projection

    sceGumMatrixMode(
        GU_PROJECTION
    );

    sceGumLoadIdentity();

    sceGumPerspective(
        65.0f,
        480.0f/272.0f,
        0.1f,
        100.0f
    );

    // Camera

    sceGumMatrixMode(GU_VIEW);

    sceGumLoadIdentity();

    ScePspFVector3 eye = {

        player.x +
        sinf(camera)*4.5f,

        3.5f,

        player.z +
        cosf(camera)*4.5f
    };

    ScePspFVector3 target = {

        player.x,
        1.2f,
        player.z
    };

    ScePspFVector3 up = {
        0,1,0
    };

    sceGumLookAt(
        &eye,
        &target,
        &up
    );

    sceGumMatrixMode(GU_MODEL);

    sceGumLoadIdentity();

    // Map

    if(state < 2) {

        lobby();

    } else {

        office();
    }

    // Animated coin

    if(state == 2) {

        cube(
            coinX,
            0.65f +
            sinf(clockTime*3)*0.1f,
            coinZ,
            0.4f,
            0.4f,
            0.12f,
            RGB(255,210,30)
        );
    }

    // Player

    person(
        player,
        walk,
        moving
    );

    // NPC

    for(int i = 0; i < BOT_COUNT; i++) {

        person(
            bots[i],
            clockTime*8+i,
            1
        );
    }

    // New graphical GUI

    panels();

    sceGuFinish();

    sceGuSync(0,0);

    sceDisplayWaitVblankStart();

    sceGuSwapBuffers();
}

// =====================================
// MAIN GAME
// =====================================

int main(void) {

    initGraphics();

    sceCtrlSetSamplingCycle(0);

    sceCtrlSetSamplingMode(
        PSP_CTRL_MODE_ANALOG
    );

    SceCtrlData pad = {0};

    unsigned int previous = 0;

    unsigned long long last =
        sceKernelGetSystemTimeWide();

    // MAIN LOOP

    for(;;) {

        sceCtrlReadBufferPositive(
            &pad,
            1
        );

        unsigned long long now =
            sceKernelGetSystemTimeWide();

        float dt = fminf(
            0.1f,
            (now-last)/1000000.0f
        );

        last = now;

        clockTime += dt;

        unsigned int pressed =
            pad.Buttons & ~previous;

        previous = pad.Buttons;

        // Exit game

        if(pressed & PSP_CTRL_START) {

            break;
        }

        // Play game

        if(
            state == 0 &&
            (pressed & PSP_CTRL_CROSS)
        ) {

            state = 1;

            timer = LOBBY_TIME;

            inventory = 0;
        }

        // Open inventory

        if(
            (state == 1 || state == 2) &&
            (pressed & PSP_CTRL_SQUARE)
        ) {

            inventory = !inventory;
        }

        // Update game

        updateGame(dt);

        int moving = movePlayer(
            pad,
            dt
        );

        updateCoins();

        updateBots(dt);

        // Draw game

        drawFrame(moving);
    }

    sceGuTerm();

    sceKernelExitGame();

    return 0;
}
