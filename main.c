#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <stdlib.h>
PSP_MODULE_INFO("MM2 Offline",0,1,0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
#define W 30
#define H 16
static const char *map[H]={
"##############################",
"#............................#",
"#..######.........######.....#",
"#..#...................#.....#",
"#..#......#######......#.....#",
"#.........#.....#............#",
"#.........#.....#............#",
"#............................#",
"#....#####........#####......#",
"#....#................#......#",
"#....#................#......#",
"#.........########...........#",
"#............................#",
"#..######..........######....#",
"#............................#",
"##############################"};
static int x=1,y=1,bx[5],by[5],cx[8],cy[8],taken[8],score,frame;
static int freecell(int a,int b){return a>0&&a<W-1&&b>0&&b<H-1&&map[b][a]!='#';}
static void reset(void){int i;x=y=1;score=frame=0;for(i=0;i<5;i++){do{bx[i]=1+rand()%(W-2);by[i]=1+rand()%(H-2);}while(!freecell(bx[i],by[i]));}for(i=0;i<8;i++){do{cx[i]=1+rand()%(W-2);cy[i]=1+rand()%(H-2);}while(!freecell(cx[i],cy[i]));taken[i]=0;}}
int main(void){SceCtrlData p;int i,j,k,dx,dy,state=0;unsigned prev=0;pspDebugScreenInit();sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);reset();while(1){sceCtrlReadBufferPositive(&p,1);unsigned pressed=p.Buttons&~prev;prev=p.Buttons;if(pressed&PSP_CTRL_START)break;if(state!=1){pspDebugScreenClear();pspDebugScreenSetXY(0,2);pspDebugScreenPrintf("MM2 OFFLINE - PSP 0.1\n\n%s\n\nX: %s\nSTART: Exit\n",state==0?"Mystery coin hunt":score==8?"Round complete!":"Time is up!",state==0?"Play":"Play again");if(pressed&PSP_CTRL_CROSS){reset();state=1;} }else{frame++;if(frame%7==0){dx=dy=0;if((p.Buttons&PSP_CTRL_LEFT)||p.Lx<70)dx=-1;else if((p.Buttons&PSP_CTRL_RIGHT)||p.Lx>185)dx=1;else if((p.Buttons&PSP_CTRL_UP)||p.Ly<70)dy=-1;else if((p.Buttons&PSP_CTRL_DOWN)||p.Ly>185)dy=1;if(freecell(x+dx,y+dy)){x+=dx;y+=dy;}for(i=0;i<8;i++)if(!taken[i]&&x==cx[i]&&y==cy[i]){taken[i]=1;score++;}}if(frame%20==0)for(i=0;i<5;i++){int d=rand()%4;dx=(d==0)-(d==1);dy=(d==2)-(d==3);if(freecell(bx[i]+dx,by[i]+dy)){bx[i]+=dx;by[i]+=dy;}}pspDebugScreenSetXY(0,0);pspDebugScreenSetTextColor(0xffffffff);pspDebugScreenPrintf("MM2 OFFLINE  Coins: %d/8  Time: %3d\n\n",score,90-frame/60);for(j=0;j<H;j++){for(i=0;i<W;i++){char c=map[j][i];unsigned color=c=='#'?0xffaaaaaa:0xff555555;for(k=0;k<8;k++)if(!taken[k]&&cx[k]==i&&cy[k]==j){c='o';color=0xff00ffff;}for(k=0;k<5;k++)if(bx[k]==i&&by[k]==j){c='N';color=0xffffaa44;}if(x==i&&y==j){c='P';color=0xff55ff55;}pspDebugScreenSetTextColor(color);pspDebugScreenPrintf("%c ",c);}pspDebugScreenPrintf("\n");}pspDebugScreenSetTextColor(0xffffffff);pspDebugScreenPrintf("\nP: You   N: NPC   o: Coin\nD-pad / analog: Move   START: Exit\n");if(score==8||frame>=5400)state=2;}sceDisplayWaitVblankStart();}sceKernelExitGame();return 0;}
