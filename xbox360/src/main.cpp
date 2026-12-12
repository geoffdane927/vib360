#include <xtl.h>
#include <d3d9.h>
#include <math.h>
#include "game.h"
#include "audio_cd.h"
#include "shaders_generated.h"

static Direct3D *g_d3d = NULL;
static D3DDevice *g_device = NULL;
static D3DVertexDeclaration *g_vertexDecl=NULL;
static D3DVertexShader *g_vertexShader=NULL;
static D3DPixelShader *g_pixelShader=NULL;
static VibGame g_game;

struct Vertex { float x,y,z,w,r,g,b,a; };
static Vertex g_vertices[32768];
static unsigned g_vertexCount=0;
static void addVertex(float x,float y,DWORD color)
{
    if(g_vertexCount<32768){
        Vertex *v=&g_vertices[g_vertexCount++];
        v->x=(x/640.0f)-1.0f;v->y=1.0f-(y/360.0f);v->z=0.0f;v->w=1.0f;
        v->r=(float)((color>>16)&255)/255.0f;v->g=(float)((color>>8)&255)/255.0f;
        v->b=(float)(color&255)/255.0f;v->a=(float)((color>>24)&255)/255.0f;
    }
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
    g_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,g_vertexCount/3,g_vertices,sizeof(Vertex));
    g_vertexCount=0;
}
static void ellipse(float x,float y,float rx,float ry,DWORD color)
{
    int i;
    for(i=0;i<28;i++){
        float a=(float)i*6.2831853f/28.0f,b=(float)(i+1)*6.2831853f/28.0f;
        line(x+cosf(a)*rx,y+sinf(a)*ry,x+cosf(b)*rx,y+sinf(b)*ry,color);
    }
}
static void circle(float x,float y,float r,DWORD color){ellipse(x,y,r,r,color);}
static float ribbonY(float x){
    float phase=(g_game.screen==VIB_SCREEN_PLAY)?g_game.beatClock:g_game.animationClock*1.7f;
    return 530.0f+sinf(x*0.010f+phase*1.7f)*7.0f;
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
static void timeString(int seconds,char *out)
{
    int minutes,remaining;
    if(seconds<0)seconds=0;
    minutes=seconds/60;remaining=seconds%60;
    out[0]=(char)('0'+(minutes/10)%10);
    out[1]=(char)('0'+minutes%10);
    out[2]=':';
    out[3]=(char)('0'+remaining/10);
    out[4]=(char)('0'+remaining%10);
    out[5]=0;
}
static void ShutdownVideo()
{
    if(g_pixelShader){D3DResource_Release((D3DResource *)g_pixelShader);g_pixelShader=NULL;}
    if(g_vertexShader){D3DResource_Release((D3DResource *)g_vertexShader);g_vertexShader=NULL;}
    if(g_vertexDecl){D3DResource_Release((D3DResource *)g_vertexDecl);g_vertexDecl=NULL;}
    if(g_device){g_device->Release();g_device=NULL;}
    if(g_d3d){g_d3d->Release();g_d3d=NULL;}
}
static bool InitializeVideo()
{
    static const D3DVERTEXELEMENT9 elements[]={
        {0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},
        {0,16,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_COLOR,0},
        D3DDECL_END()
    };
    D3DPRESENT_PARAMETERS pp;
    ZeroMemory(&pp,sizeof(pp));
    pp.BackBufferWidth=1280;pp.BackBufferHeight=720;
    pp.BackBufferFormat=D3DFMT_A8R8G8B8;pp.BackBufferCount=2;
    pp.MultiSampleType=D3DMULTISAMPLE_NONE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
    pp.hDeviceWindow=NULL;pp.Windowed=FALSE;pp.EnableAutoDepthStencil=FALSE;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_ONE;
    g_d3d=Direct3DCreate9(D3D_SDK_VERSION);
    if(!g_d3d)return false;
    if(FAILED(g_d3d->CreateDevice(0,D3DDEVTYPE_HAL,NULL,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,(D3DDevice **)&g_device)))goto fail;
    if(FAILED(g_device->CreateVertexDeclaration(elements,&g_vertexDecl)))goto fail;
    if(FAILED(g_device->CreateVertexShader(g_vibVertexShader,&g_vertexShader)))goto fail;
    if(FAILED(g_device->CreatePixelShader(g_vibPixelShader,&g_pixelShader)))goto fail;
    g_device->SetVertexDeclaration(g_vertexDecl);
    g_device->SetVertexShader(g_vertexShader);
    g_device->SetPixelShader(g_pixelShader);
    g_device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    g_device->SetRenderState(D3DRS_ZENABLE,FALSE);
    g_device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    return true;
fail:
    ShutdownVideo();
    return false;
}
static void draw_player()
{
    const DWORD white=D3DCOLOR_XRGB(245,245,235), black=D3DCOLOR_XRGB(0,0,0);
    const float phase=g_game.animationClock*11.0f;
    const float stride=sinf(phase)*13.0f;
    const float ground=ribbonY(248.0f);
    float action=0.0f;
    unsigned move=0;
    float y=ground-40.0f+fabsf(sinf(phase))*2.5f;
    if(g_game.actionTimer>0){action=sinf((30.0f-(float)g_game.actionTimer)*(3.14159265f/30.0f));move=g_game.playerMove;}
    if(move&VIB_OBS_PIT)y-=18.0f*action;
    else if(g_game.actionTimer>0)y-=6.0f*action;
    if(move&VIB_OBS_LOOP)y+=5.0f*action;
    if(g_game.stumbleTimer>0)y+=sinf((float)g_game.stumbleTimer*0.55f)*9.0f;
    if(g_game.playerForm==3){
        line(224,y+18,235,y+9,white);line(235,y+9,247,y+16,white);
        line(247,y+16,260,y+10,white);line(260,y+10,273,y+17,white);
        circle(278,y+10,10,white);circle(282,y+7,1.8f,black);
        return;
    }
    if(g_game.playerForm==2){
        ellipse(250,y+10,23,17,white);
        ellipse(249,y-12,17,15,white);
        circle(238,y-24,6,white);circle(260,y-24,6,white);
        circle(240,y-24,2,black);circle(262,y-24,2,black);
        line(235,y+18,220,y+31,white);line(220,y+31,210,y+31,white);
        line(264,y+18,280,y+31,white);line(280,y+31,290,y+31,white);
        if(move&VIB_OBS_BLOCK){
            line(238,y+2,220,y-8,white);line(220,y-8,207,y-8,white);
            line(260,y+2,280,y-8,white);line(280,y-8,293,y-8,white);
        }else if(move&VIB_OBS_WAVE){
            line(262,y+2,275,y-9,white);line(275,y-9,278,y-28,white);
        }else{
            line(238,y+3,226,y+14,white);line(262,y+3,274,y+14,white);
        }
        return;
    }
    /* Rabbit-form wireframe rebuilt from public in-game/model-sheet references.
       The PS1 character is a flat, articulated collection of angular TMD objects,
       not the rounded mascot previously drawn here. */
    {
        float bob=fabsf(sinf(phase))*2.0f;
        float hx=250.0f, hy=y-18.0f+bob;
        float earL=0.0f,earR=0.0f;
        float armLx=218.0f,armLy=y+5.0f,armRx=282.0f,armRy=y+5.0f;
        float footL=224.0f+stride,footR=276.0f-stride;
        float kneeL=235.0f+stride,kneeR=265.0f-stride;
        if(g_game.stumbleTimer>0){earL=13.0f;earR=-10.0f;}
        if(move&VIB_OBS_BLOCK){armLx=207;armLy=y-13;armRx=293;armRy=y-13;}
        if(move&VIB_OBS_LOOP){armLx=240;armLy=y+11;armRx=260;armRy=y+11;}
        if(move&VIB_OBS_WAVE){armRx=286;armRy=y-29;}
        if(move&VIB_OBS_PIT){kneeL=242;kneeR=258;footL=232;footR=268;}
        /* Long, hollow, faceted ears. */
        line(hx-7,hy-20,hx-25,hy-66+earL,white);
        line(hx-25,hy-66+earL,hx-16,hy-82+earL,white);
        line(hx-16,hy-82+earL,hx-2,hy-27,white);
        line(hx-7,hy-20,hx-16,hy-82+earL,white);
        line(hx+5,hy-21,hx+21,hy-64+earR,white);
        line(hx+21,hy-64+earR,hx+34,hy-78+earR,white);
        line(hx+34,hy-78+earR,hx+14,hy-25,white);
        line(hx+5,hy-21,hx+34,hy-78+earR,white);
        /* Angular head and muzzle, with the characteristic protruding eyes. */
        line(hx-20,hy-17,hx-15,hy-31,white);
        line(hx-15,hy-31,hx-3,hy-38,white);
        line(hx-3,hy-38,hx+14,hy-34,white);
        line(hx+14,hy-34,hx+23,hy-20,white);
        line(hx+23,hy-20,hx+18,hy-7,white);
        line(hx+18,hy-7,hx+1,hy-2,white);
        line(hx+1,hy-2,hx-16,hy-5,white);
        line(hx-16,hy-5,hx-20,hy-17,white);
        line(hx-17,hy-18,hx-7,hy-25,white);
        line(hx-7,hy-25,hx+4,hy-17,white);
        line(hx+4,hy-17,hx+15,hy-25,white);
        line(hx+15,hy-25,hx+22,hy-17,white);
        /* Faceted eye cages: deliberately polygonal rather than round dots. */
        line(hx-25,hy-27,hx-20,hy-36,white);line(hx-20,hy-36,hx-10,hy-39,white);
        line(hx-10,hy-39,hx-3,hy-31,white);line(hx-3,hy-31,hx-8,hy-21,white);
        line(hx-8,hy-21,hx-19,hy-20,white);line(hx-19,hy-20,hx-25,hy-27,white);
        line(hx-20,hy-36,hx-8,hy-21,white);line(hx-10,hy-39,hx-19,hy-20,white);
        line(hx+8,hy-31,hx+14,hy-40,white);line(hx+14,hy-40,hx+25,hy-37,white);
        line(hx+25,hy-37,hx+29,hy-27,white);line(hx+29,hy-27,hx+21,hy-19,white);
        line(hx+21,hy-19,hx+10,hy-21,white);line(hx+10,hy-21,hx+8,hy-31,white);
        line(hx+14,hy-40,hx+21,hy-19,white);line(hx+25,hy-37,hx+10,hy-21,white);
        /* Thin torso, shoulders and articulated limbs. */
        line(hx-8,hy-2,hx-13,y+15,white);line(hx-13,y+15,hx-4,y+29,white);
        line(hx-4,y+29,hx+7,y+30,white);line(hx+7,y+30,hx+13,hy-1,white);
        line(hx-8,hy+1,hx-17,y+4,white);line(hx-17,y+4,armLx,armLy,white);
        line(hx+10,hy+1,hx+18,y+4,white);line(hx+18,y+4,armRx,armRy,white);
        if(move&VIB_OBS_LOOP){
            line(armLx,armLy,250,y+20,white);line(armRx,armRy,250,y+20,white);
        }
        line(hx-4,y+29,kneeL,y+43,white);line(kneeL,y+43,footL,y+48,white);
        line(hx+7,y+30,kneeR,y+43,white);line(kneeR,y+43,footR,y+46,white);
        line(footL,y+48,footL-10,y+46,white);line(footR,y+46,footR+10,y+44,white);
        /* Super form adds a small angular crown and fairy wings. */
        if(g_game.playerForm==0){
            line(hx-15,hy-35,hx-19,hy-48,white);line(hx-19,hy-48,hx-7,hy-40,white);
            line(hx-7,hy-40,hx,hy-53,white);line(hx,hy-53,hx+7,hy-40,white);
            line(hx+7,hy-40,hx+19,hy-48,white);line(hx+19,hy-48,hx+15,hy-35,white);
            line(hx-12,y+9,hx-39,y-4,white);line(hx-39,y-4,hx-25,y+21,white);
            line(hx-25,y+21,hx-12,y+9,white);
            line(hx+12,y+9,hx+39,y-4,white);line(hx+39,y-4,hx+25,y+21,white);
            line(hx+25,y+21,hx+12,y+9,white);
        }
    }
}
static void draw_controller(float cx,float cy,int page)
{
    const DWORD white=D3DCOLOR_XRGB(220,225,235),yellow=D3DCOLOR_XRGB(255,220,80);
    const DWORD pink=D3DCOLOR_XRGB(255,100,180),cyan=D3DCOLOR_XRGB(90,235,235);
    DWORD dpad=(page==1||page==3)?yellow:white;
    DWORD lb=(page==2||page==3)?pink:white;
    DWORD rb=(page==2||page==3)?pink:white;
    DWORD face=(page==1||page==3)?cyan:white;
    ellipse(cx,cy,166,55,white);
    line(cx-115,cy+20,cx-150,cy+83,white);line(cx-150,cy+83,cx-105,cy+104,white);
    line(cx+115,cy+20,cx+150,cy+83,white);line(cx+150,cy+83,cx+105,cy+104,white);
    line(cx-115,cy-42,cx-75,cy-64,white);line(cx+115,cy-42,cx+75,cy-64,white);
    line(cx-95,cy-55,cx-55,cy-55,lb);line(cx+55,cy-55,cx+95,cy-55,rb);
    text("LB LT",cx-115,cy-72,2,lb);text("RB RT",cx+68,cy-72,2,rb);
    line(cx-112,cy-8,cx-112,cy+28,white);line(cx-130,cy+10,cx-94,cy+10,white);
    line(cx-112,cy-8,cx-112,cy+28,dpad);
    circle(cx-54,cy+20,16,white);circle(cx+10,cy+20,16,white);
    circle(cx+86,cy-5,12,white);circle(cx+111,cy-30,12,white);
    circle(cx+136,cy-5,12,white);circle(cx+111,cy+20,12,white);
    text("X",cx+108,cy-35,2,white);text("Y",cx+132,cy-10,2,face);
    text("A",cx+108,cy+15,2,face);text("B",cx+157,cy-10,2,white);
    text("UP DOWN",cx-160,cy+42,2,dpad);
}
static void draw_obstacle(const VibObstacle *o)
{
    const DWORD c=D3DCOLOR_XRGB(245,245,235);
    const float x=o->x, base=ribbonY(o->x), w=o->width;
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
    char buf[24],countbuf[24]; int i;
    g_vertexCount=0;
    g_device->Clear(0,NULL,D3DCLEAR_TARGET,D3DCOLOR_XRGB(0,0,0),1.0f,0);
    g_device->BeginScene();
    if(g_game.screen==VIB_SCREEN_TITLE){
        text("VIB RIBBON",430,190,12,white);text("XBOX 360",510,335,5,cyan);text("PRESS A TO START",450,535,4,pink);
        circle(640,300,92,white);
        {int road;float px=70.0f,py=ribbonY(px);for(road=1;road<=64;road++){float nx=70.0f+road*17.8f,ny=ribbonY(nx);line(px,py,nx,ny,cyan);px=nx;py=ny;}}
        draw_player();
    } else if(g_game.screen==VIB_SCREEN_MENU){
        static const char *courseNames[VIB_COURSE_COUNT]={
            "BRONZE","SILVER","GOLD","ONE TRACK",
            "ALL TRACKS","SPEED COURSE 1","SPEED COURSE 2","SPEED COURSE 3",
            "IN ORDER","TUTORIAL","OPTIONS"
        };
        text("SELECT COURSE",460,75,6,white);
        text("UP DOWN SELECT   A START   B BACK",385,120,2,white);
        for(i=0;i<VIB_COURSE_COUNT;i++){
            DWORD color=(i==g_game.selectedCourse)?yellow:white;
            text(courseNames[i],390,155+i*43,3,color);
            if(i==g_game.selectedCourse)line(350,172+i*43,370,172+i*43,color);
        }
        if(g_game.selectedCourse<VIB_COURSE_TUTORIAL){
            text(g_game.selectedCourse>=VIB_COURSE_SPEED_1&&g_game.selectedCourse<=VIB_COURSE_SPEED_3?"TOP TIMES":"TOP SCORES",900,185,3,cyan);
            for(i=0;i<3;i++){
                char rankText[4];
                rankText[0]=(char)('1'+i);rankText[1]=0;
                if(g_game.selectedCourse>=VIB_COURSE_SPEED_1&&g_game.selectedCourse<=VIB_COURSE_SPEED_3)
                    timeString(g_game.highScores[g_game.selectedCourse][i],buf);
                else number(g_game.highScores[g_game.selectedCourse][i],buf);
                text(rankText,910,235+i*45,3,white);text(buf,970,235+i*45,3,yellow);
            }
        }
        if(g_game.selectedCourse==VIB_COURSE_ONE_TRACK||
           (g_game.selectedCourse>=VIB_COURSE_SPEED_1&&g_game.selectedCourse<=VIB_COURSE_SPEED_3)){
            {const VibCdTrack *selected=VibAudio_GetTrack((unsigned)g_game.cdTrackIndex);
             number(selected?(int)selected->number:g_game.cdTrackIndex+1,buf);}
            number((int)g_game.cdTrackCount,countbuf);
            text("TRACK",390,610,3,cyan);text(buf,500,610,3,yellow);
            text("OF",550,610,3,white);text(countbuf,590,610,3,yellow);
            text("LEFT RIGHT CHOOSE TRACK - X RESCAN",330,650,3,cyan);
        }else if(g_game.selectedCourse==VIB_COURSE_ALL_TRACKS||g_game.selectedCourse==VIB_COURSE_IN_ORDER){
            number((int)g_game.cdTrackCount,countbuf);
            text("ALL AUDIO TRACKS",430,610,3,cyan);text(countbuf,760,610,3,yellow);
            text("X RESCAN DISC",510,650,3,cyan);
        }else if(g_game.selectedCourse<=VIB_COURSE_GOLD){
            text("USES CD TRACKS WHEN AVAILABLE - OTHERWISE DEMO MUSIC",210,620,3,cyan);
            text("X RESCAN DISC",510,655,3,cyan);
        }
        if(g_game.audioError==3)
            text("DISC READ ERROR - X RESCAN",420,685,3,pink);
        else if(g_game.selectedCourse>=VIB_COURSE_ONE_TRACK&&g_game.selectedCourse<=VIB_COURSE_IN_ORDER&&!g_game.cdReady)
            text(g_game.audioError==2?"CD READ FAILED - X RESCAN":"INSERT AUDIO CD - X RESCAN",410,685,3,pink);
    } else if(g_game.screen==VIB_SCREEN_TUTORIAL){
        text("HOW TO PLAY",455,95,7,white);
        if(g_game.tutorialPage==0){text("VIBRI RUNS ALONG THE RIBBON",250,240,4,cyan);text("READ THE SHAPE AND PRESS ITS BUTTON",210,315,3,white);}
        if(g_game.tutorialPage==1){text("UP DOWN - PIT    Y A - WAVE",285,240,4,yellow);text("PRESS THE MATCHING BUTTON NEAR THE SHAPE",180,315,3,white);}
        if(g_game.tutorialPage==2){text("LB LT - BLOCK    RB RT - LOOP",235,240,4,pink);text("TRIGGERS AND SHOULDERS ARE ALIASES",230,315,3,cyan);}
        if(g_game.tutorialPage==3){text("COMBINED SHAPES NEED BOTH BUTTONS",205,240,4,yellow);text("PRESS BOTH ACTIONS IN THE TIMING WINDOW",185,315,3,white);}
        if(g_game.tutorialPage==4){text("BUILD A CHAIN WITH CLEAN HITS",245,235,4,cyan);text("18 HITS REACH QUEEN FORM",285,300,4,yellow);text("MISSES BREAK YOUR CHAIN AND REVERSE EVOLUTION",130,350,3,pink);}
        draw_controller(640,465,g_game.tutorialPage);
        text("A NEXT     B PREVIOUS",405,625,4,white);
    } else if(g_game.screen==VIB_SCREEN_OPTIONS){
        text("OPTIONS",510,100,7,white);
        text("UP DOWN SELECT   LEFT RIGHT CHANGE",350,155,3,white);
        text("SOUND EFFECTS",400,260,4,g_game.optionSelection==0?yellow:white);
        text(g_game.soundEffectsEnabled?"ON":"OFF",790,260,4,g_game.soundEffectsEnabled?cyan:pink);
        text("CONTROLLER VIBRATION",400,345,4,g_game.optionSelection==1?yellow:white);
        text(g_game.vibrationEnabled?"ON":"OFF",790,345,4,g_game.vibrationEnabled?cyan:pink);
        text("B BACK",550,600,4,white);
    } else if(g_game.screen==VIB_SCREEN_ANALYZING){
        char progress[24];int pct=(int)(VibAudio_AnalysisProgress()*100.0f);
        text("ANALYZING AUDIO CD",370,190,7,white);
        text("PLAYLIST",440,265,3,cyan);number(g_game.trackQueueIndex+1,buf);text(buf,565,265,4,yellow);text("OF",620,265,3,white);number(g_game.trackQueueCount,countbuf);text(countbuf,665,265,3,yellow);
        text("DISC TRACK",440,315,3,cyan);
        {const VibCdTrack *selected=VibAudio_GetTrack((unsigned)g_game.cdTrackIndex);
         number(selected?(int)selected->number:g_game.cdTrackIndex+1,buf);}
        text(buf,610,315,4,yellow);
        text("READING MUSIC AND BUILDING COURSE",285,365,3,white);number(pct,progress);text(progress,585,435,6,cyan);text("PERCENT COMPLETE",470,490,3,white);text("B CANCEL",555,575,4,pink);
    } else if(g_game.screen==VIB_SCREEN_PLAY){
        text("SCORE",65,45,3,white);number(g_game.score,buf);text(buf,65,75,4,yellow);
        text("EVOLVE",1050,45,3,white);number(g_game.combo,buf);text(buf,1050,75,4,pink);
        text("CHAIN",1050,110,3,white);number(g_game.chain,buf);text(buf,1050,140,4,cyan);
        text("STAGE",65,140,2,white);number(g_game.level/3,buf);text(buf,165,140,2,yellow);
        text("MISSES",65,170,2,white);number(g_game.missesInStage,buf);text(buf,165,170,2,pink);
        text("OF 3",195,170,2,white);
        quad(65,195,100,4,D3DCOLOR_XRGB(55,65,80));
        quad(65,195,100.0f*(float)g_game.missesInStage/3.0f,4,pink);
        {float pos=g_game.audioMode?VibAudio_GetPositionSeconds():VibAudio_GetDemoPositionSeconds();
         float duration=g_game.audioMode?VibAudio_GetDurationSeconds():8.0f;
         float fraction=duration>0.0f?pos/duration:0.0f;
         if(!g_game.audioMode)fraction-=floorf(fraction);
         if(fraction<0.0f)fraction=0.0f;if(fraction>1.0f)fraction=1.0f;
         quad(320,32,640,5,D3DCOLOR_XRGB(55,65,80));quad(320,32,640*fraction,5,cyan);}
        text("FORM",560,45,3,white);
        text(g_game.playerForm==0?"QUEEN":(g_game.playerForm==1?"RABBIT":(g_game.playerForm==2?"FROG":"WORM")),560,75,3,yellow);
        if(g_game.speedCourse){
            int speedProgress=g_game.speedPoints>0?(g_game.speedScored*100/g_game.speedPoints):0;
            if(speedProgress>100)speedProgress=100;
            text("SPEED COURSE",825,45,2,cyan);
            number(speedProgress,buf);text(buf,825,75,3,yellow);text("PERCENT",885,75,2,white);
            quad(825,105,210,5,D3DCOLOR_XRGB(55,65,80));
            quad(825,105,210.0f*(float)speedProgress/100.0f,5,cyan);
        }
        if(g_game.audioMode){
            const VibCdTrack *track=VibAudio_GetTrack((unsigned)g_game.cdTrackIndex);
            text("DISC TRACK",555,112,2,cyan);
            number(track?(int)track->number:g_game.cdTrackIndex+1,buf);
            text(buf,690,112,2,yellow);
            number(g_game.trackQueueIndex+1,countbuf);
            text("PLAYLIST",555,137,2,white);text(countbuf,690,137,2,yellow);
            text("OF",720,137,2,white);number(g_game.trackQueueCount,countbuf);text(countbuf,750,137,2,yellow);
        }else if(g_game.demoMusicMode){
            text("DEMO MUSIC",555,112,2,cyan);
        }
        {int road;float px=70.0f,py=ribbonY(px);for(road=1;road<=64;road++){float nx=70.0f+road*17.8f,ny=ribbonY(nx);line(px,py,nx,ny,cyan);px=nx;py=ny;}}
        for(i=0;i<g_game.obstacleCount;i++)draw_obstacle(&g_game.obstacles[i]);
        draw_player();
        text("LB LT BLOCK  RB RT LOOP  UP DOWN PIT  Y A WAVE",180,645,3,white);text("BACK PAUSE",540,680,2,pink);
        if(g_game.paused){text("PAUSED",540,300,8,yellow);text("BACK TO RESUME",475,385,3,white);}
    } else {
        text(g_game.audioError==3?"DISC READ ERROR":(g_game.gameOver?"GAME OVER":"RUN COMPLETE"),390,155,8,white);text("FINAL SCORE",460,295,4,cyan);
        number(g_game.score,buf);text(buf,560,350,7,yellow);
        text("BEST COMBO",465,455,4,pink);number(g_game.bestCombo,buf);text(buf,700,455,4,pink);
        text("MISSES",465,510,3,cyan);number(g_game.misses,buf);text(buf,600,510,3,white);
        text("RANK",760,510,3,cyan);text(g_game.playerForm==0?"S":(g_game.playerForm==1?"A":(g_game.playerForm==2?"B":"C")),850,510,4,yellow);
        if(g_game.speedCourse){
            text("TIME",430,555,3,cyan);timeString(g_game.resultTimeSeconds,buf);text(buf,530,555,4,yellow);
            text("SPEED",760,555,3,cyan);number(g_game.speedScored,buf);text(buf,870,555,3,yellow);
        }else{
            text("FORM BONUS",430,555,3,cyan);number(g_game.courseBonus,buf);text(buf,620,555,3,yellow);
            text("TOTAL",760,555,3,cyan);number(g_game.finalScore,buf);text(buf,870,555,3,yellow);
        }
        if(g_game.newHighScore){text("NEW HIGH SCORE",430,595,4,pink);number(g_game.highScoreRank+1,buf);text("PLACE",680,595,3,white);text(buf,780,595,3,yellow);}
        text("A AGAIN   B MENU",470,645,4,white);
    }
    flushGeometry();
    g_device->EndScene();
    g_device->Present(NULL,NULL,NULL,NULL);
}
void __cdecl main()
{
    XINPUT_STATE pad; LARGE_INTEGER frequency,last,now;
    VibGame_Init(&g_game);
    if(VibAudio_Initialize()){
        bool discReady=VibAudio_DiscPresent();
        unsigned trackCount=VibAudio_GetTrackCount();
        VibGame_SetAudioDisc(&g_game,discReady,trackCount);
    }
    if(!InitializeVideo()){VibAudio_Shutdown();return;}
    QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&last);
    while(g_game.running){
        float dt;
        ZeroMemory(&pad,sizeof(pad));XInputGetState(0,&pad);
        QueryPerformanceCounter(&now);
        dt=(float)(now.QuadPart-last.QuadPart)/(float)frequency.QuadPart;last=now;
        VibGame_Update(&g_game,&pad.Gamepad,dt);
        {
            XINPUT_VIBRATION vibration;ZeroMemory(&vibration,sizeof(vibration));
            if(g_game.vibrationEnabled&&g_game.rumbleTimer>0){vibration.wLeftMotorSpeed=g_game.rumbleStrength;vibration.wRightMotorSpeed=g_game.rumbleStrength;}
            XInputSetState(0,&vibration);
        }
        render();
    }
    {XINPUT_VIBRATION vibration;ZeroMemory(&vibration,sizeof(vibration));XInputSetState(0,&vibration);}
    VibAudio_Shutdown();
    ShutdownVideo();
}
