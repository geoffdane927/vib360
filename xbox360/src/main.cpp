#include <xtl.h>
#include <d3d9.h>
#include <math.h>
#include "game.h"
#include "audio_cd.h"

static IDirect3D9 *g_d3d = NULL;
static D3DDevice *g_device = NULL;
static VibGame g_game;

struct Vertex { float x,y,z,rhw; DWORD color; };
#define VIB_FVF (D3DFVF_XYZRHW | D3DFVF_DIFFUSE)
static Vertex g_vertices[32768];
static unsigned g_vertexCount=0;
static void addVertex(float x,float y,DWORD color)
{
    if(g_vertexCount<32768){Vertex *v=&g_vertices[g_vertexCount++];v->x=x;v->y=y;v->z=0;v->rhw=1;v->color=color;}
}
static void quad(float x,float y,float w,float h,DWORD color)
{
    addVertex(x,y,color);addVertex(x+w,y,color);addVertex(x,y+h,color);
    addVertex(x,y+h,color);addVertex(x+w,y,color);addVertex(x+w,y+h,color);
}
static void line(float x1,float y1,float x2,float y2,DWORD color)
{
    float dx=x2-x1,dy=y2-y1,len=sqrtf(dx*dx+dy*dy),nx,ny;
    if(len<0.001f)return;nx=-dy/len;ny=dx/len;
    addVertex(x1+nx,y1+ny,color);addVertex(x2+nx,y2+ny,color);addVertex(x1-nx,y1-ny,color);
    addVertex(x1-nx,y1-ny,color);addVertex(x2+nx,y2+ny,color);addVertex(x2-nx,y2-ny,color);
}
static void flushGeometry()
{
    if(!g_vertexCount)return;
    g_device->SetFVF(VIB_FVF);
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,g_vertexCount/3,g_vertices,sizeof(Vertex));
    g_vertexCount=0;
}
static void circle(float x,float y,float r,DWORD color)
{
    int i;
    for(i=0;i<24;i++){
        float a=(float)i*6.2831853f/24.0f, b=(float)(i+1)*6.2831853f/24.0f;
        line(x+cosf(a)*r,y+sinf(a)*r,x+cosf(b)*r,y+sinf(b)*r,color);
    }
}
static const unsigned char glyphs[36][7]={
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},
{31,16,16,30,1,1,30},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{28,18,17,17,17,18,28},
{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
};
static void text(const char *s,float x,float y,float scale,DWORD color)
{
    while(*s){
        char ch=*s++; int index=-1,row,col;
        if(ch>='0'&&ch<='9') index=ch-'0';
        else if(ch>='A'&&ch<='Z') index=ch-'A'+10;
        if(index>=0){
            for(row=0;row<7;row++) for(col=0;col<5;col++)
                if(glyphs[index][row]&(1<<(4-col))) quad(x+col*scale,y+row*scale,scale,scale,color);
        } else if(ch=='-') line(x,y+3*scale,x+4*scale,y+3*scale,color);
        x+=6*scale;
    }
}
static void number(int value,char *out)
{
    char temp[16]; int n=0,i=0;
    if(value==0){out[0]='0';out[1]=0;return;}
    if(value<0){out[i++]='-';value=-value;}
    while(value>0&&n<14){temp[n++]=(char)('0'+value%10);value/=10;}
    while(n>0)out[i++]=temp[--n];
    out[i]=0;
}
static bool InitializeVideo()
{
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp,sizeof(pp));
    pp.BackBufferWidth=1280; pp.BackBufferHeight=720;
    pp.BackBufferFormat=D3DFMT_A8R8G8B8; pp.BackBufferCount=2;
    pp.MultiSampleType=D3DMULTISAMPLE_NONE; pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow=NULL; pp.Windowed=FALSE; pp.EnableAutoDepthStencil=FALSE;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_ONE;
    g_d3d=Direct3DCreate9(D3D_SDK_VERSION);
    if(!g_d3d)return false;
    if(FAILED(g_d3d->CreateDevice(0,D3DDEVTYPE_HAL,NULL,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,(D3DDevice **)&g_device)))return false;
    g_device->SetRenderState(D3DRS_ZENABLE,FALSE);
    g_device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    return true;
}
static void draw_player()
{
    const DWORD white=D3DCOLOR_XRGB(245,245,235), black=D3DCOLOR_XRGB(15,16,22);
    float y=490.0f+sinf(g_game.animationClock*10.0f)*4.0f;
    if(g_game.playerForm==2)y+=14.0f;
    if(g_game.playerForm==3)y+=34.0f;
    line(248,y-22,230,y-44,white); line(248,y-22,264,y-50,white);
    line(230,y-44,228,y-66,white); line(264,y-50,273,y-72,white);
    circle(248,y-14,18,white); circle(254,y-17,2,black);
    line(248,y+3,230,y+25,white); line(248,y+3,267,y+25,white);
    line(248,y-1,225,y+9,white); line(248,y-1,270,y+9,white);
    if(g_game.playerForm==1){line(228,y-64,214,y-83,white);line(270,y-69,286,y-87,white);}
    if(g_game.playerForm==2){line(230,y+25,220,y+31,white);line(267,y+25,278,y+31,white);}
    if(g_game.playerForm==3){line(232,y+18,263,y+18,white);line(263,y+18,278,y+22,white);}
}
static void draw_obstacle(const VibObstacle *o)
{
    const DWORD c=D3DCOLOR_XRGB(245,245,235);
    const float x=o->x, base=530.0f, w=o->width;
    if(o->type&VIB_OBS_BLOCK){
        line(x,base,x,base-76,c);line(x,base-76,x+w,base-76,c);line(x+w,base-76,x+w,base,c);
    }
    if(o->type&VIB_OBS_LOOP)circle(x+w*.5f,base-38,34,c);
    if(o->type&VIB_OBS_WAVE){
        line(x,base-8,x+w*.25f,base-54,c);line(x+w*.25f,base-54,x+w*.5f,base-8,c);
        line(x+w*.5f,base-8,x+w*.75f,base-54,c);line(x+w*.75f,base-54,x+w,base-8,c);
    }
    if(o->type&VIB_OBS_PIT){
        line(x,base,x+w*.33f,base+34,c);line(x+w*.33f,base+34,x+w*.66f,base,c);
        line(x+w*.66f,base,x+w,base,c);
    }
}
static void render()
{
    const DWORD white=D3DCOLOR_XRGB(245,245,235), cyan=D3DCOLOR_XRGB(95,225,230);
    const DWORD pink=D3DCOLOR_XRGB(255,100,180), yellow=D3DCOLOR_XRGB(255,220,100);
    char buf[24]; int i;
    g_vertexCount=0;
    g_device->Clear(0,NULL,D3DCLEAR_TARGET,D3DCOLOR_XRGB(0,0,0),1.0f,0);
    g_device->BeginScene();
    if(g_game.screen==VIB_SCREEN_TITLE){
        text("VIB RIBBON",430,190,12,white);text("XBOX 360",510,335,5,cyan);text("PRESS A TO START",450,535,4,pink);
        circle(640,300,92,white);
    } else if(g_game.screen==VIB_SCREEN_MENU){
        text("VIB RIBBON",490,110,8,white);
        text("START GAME",420,280,5,g_game.selectedTrack==0?yellow:white);
        text("TUTORIAL",420,370,5,g_game.selectedTrack==1?yellow:white);
        text("PLAY AUDIO CD",420,460,5,g_game.selectedTrack==2?yellow:white);
        text("UP DOWN SELECT - A CONFIRM",340,535,3,cyan);
        if(g_game.selectedTrack==0){
            text("DIFFICULTY",440,585,3,cyan);
            text(g_game.difficulty==0?"BRONZE":(g_game.difficulty==1?"SILVER":"GOLD"),600,585,3,yellow);
            text("LEFT RIGHT CHANGE",450,625,3,white);
        }
        if(g_game.cdTrackCount){text("LEFT RIGHT CHOOSE TRACK",390,585,3,cyan);number(g_game.cdTrackIndex+1,buf);text("TRACK",535,625,3,white);text(buf,640,625,3,yellow);text("Y DIFFICULTY",800,625,3,pink);}
        else text("INSERT AUDIO CD THEN PRESS A",380,585,3,pink);
        text("B BACK",550,575,3,pink);
    } else if(g_game.screen==VIB_SCREEN_TUTORIAL){
        text("HOW TO PLAY",455,95,7,white);
        if(g_game.tutorialPage==0){text("VIBRI RUNS ALONG THE RIBBON",250,240,4,cyan);text("READ THE SHAPE AND PRESS ITS BUTTON",210,315,3,white);}
        if(g_game.tutorialPage==1){text("DOWN - PIT",460,240,5,yellow);text("PRESS DOWN JUST BEFORE THE PIT",280,315,3,white);}
        if(g_game.tutorialPage==2){text("X - WAVE     RB - LOOP",290,240,4,pink);text("LB - BLOCK",450,315,4,cyan);}
        if(g_game.tutorialPage==3){text("COMBINED SHAPES NEED BOTH BUTTONS",205,240,4,yellow);text("MISSES CHANGE VIBRIS FORM",300,315,4,white);}
        text("A NEXT     B PREVIOUS",405,560,4,white);
    } else if(g_game.screen==VIB_SCREEN_ANALYZING){
        char progress[24];int pct=(int)(VibAudio_AnalysisProgress()*100.0f);
        text("ANALYZING AUDIO CD",370,225,7,white);number(pct,progress);text(progress,585,345,6,cyan);text("PERCENT COMPLETE",470,415,3,white);text("B CANCEL",555,560,4,pink);
    } else if(g_game.screen==VIB_SCREEN_PLAY){
        text("SCORE",65,45,3,white);number(g_game.score,buf);text(buf,65,75,4,yellow);
        text("COMBO",1050,45,3,white);number(g_game.combo,buf);text(buf,1050,75,4,pink);
        line(70,530,1210,530,cyan);
        for(i=0;i<g_game.obstacleCount;i++)draw_obstacle(&g_game.obstacles[i]);
        draw_player();
        text("LB BLOCK  RB LOOP  X WAVE  DOWN PIT  BACK PAUSE",225,645,3,white);
        if(g_game.paused){text("PAUSED",540,300,8,yellow);text("BACK TO RESUME",475,385,3,white);}
    } else {
        text("RUN COMPLETE",390,155,8,white);text("FINAL SCORE",460,295,4,cyan);
        number(g_game.score,buf);text(buf,560,350,7,yellow);
        text("BEST COMBO",465,455,4,pink);number(g_game.bestCombo,buf);text(buf,700,455,4,pink);
        text("A MENU   B TITLE",470,565,4,white);
    }
    flushGeometry();
    g_device->EndScene();
    g_device->Present(NULL,NULL,NULL,NULL);
}
void __cdecl main()
{
    XINPUT_STATE pad; LARGE_INTEGER frequency,last,now;
    XInitDevices(0,NULL); VibGame_Init(&g_game);
    if(VibAudio_Initialize())VibGame_SetAudioDisc(&g_game,VibAudio_DiscPresent(),VibAudio_GetTrackCount());
    if(!InitializeVideo())for(;;)Sleep(1000);
    QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&last);
    while(g_game.running){
        float dt;
        ZeroMemory(&pad,sizeof(pad));XInputGetState(0,&pad);
        QueryPerformanceCounter(&now);
        dt=(float)(now.QuadPart-last.QuadPart)/(float)frequency.QuadPart;last=now;
        VibGame_Update(&g_game,&pad.Gamepad,dt);
        render();
    }
    VibAudio_Shutdown();
    if(g_device)g_device->Release();if(g_d3d)g_d3d->Release();
}
