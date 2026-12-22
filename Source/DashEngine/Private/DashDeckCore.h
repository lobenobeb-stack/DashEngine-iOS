#pragma once
// Standalone C++14. The UE viewport and the optional local browser preview share
// this layout, state machine, input routing and drawing code.
namespace DashDeck
{
using Ink = unsigned;
constexpr Ink Navy=0x041633, Dark=0x020D24, Ice=0xCCECFF, Sky=0x54E4FF,
    White=0xFFFFFF, Lime=0xDEFF46, Blue=0x1263EC, Coral=0xFF6570;
inline float Limit(float v,float a,float b){ return v<a?a:(v>b?b:v); }
inline float Root(float val){
    if(val<=0) return 0;
    float x=val>1?val:1;
    for(int i=0;i<12;++i) x=(x+val/x)*.5f;
    return x;
}
struct Point { float x=0,y=0; };
inline float Dist2(Point a,Point b){float x=a.x-b.x,y=a.y-b.y;return x*x+y*y;}
struct Box {
    float x,y,w,h;
    bool has(Point p)const{return p.x>=x && p.x<=x+w && p.y>=y && p.y<=y+h;}
};
enum Zone { Home, Options, Arrange, Live, Original };
enum Part { Jump, Action, Duck, Special, Left, Right, Drift, Pause, Stick, PartCount, Camera, Menu };
enum Setting { Frames, Quality, Style, Size, Alpha, Sensitivity, Buzz, Pad, Count };
enum Event { Nothing, StartMap, GoMenu, Resume, ShowHome };
struct Finger { int id=-1, part=-1; Point start, at; };
struct State {
    float w=896,h=414;
    int cfg[Count]={1,1,0,1,2,1,1,1};
    Point pos[PartCount]; // fractions of the landscape canvas
    Finger fingers[12];
    Zone page=Home;
    Event pending=Nothing;
    bool inLevel=false, dirty=false, pulse=false, rejected=false;
    int selection=-1, uiId=-1;
    Point move, look, anchor;
    Point dragFrom,dragBase;
    int nav=-1;
    float margin()const{return w*.068f;}
    float top()const{return (h-414)*.5f;}
    float ratio()const{return cfg[Size]==0?.86f:cfg[Size]==1?1.f:1.13f;}
    float opacity()const{return .4f+.2f*cfg[Alpha];}
    static int choices(int i){return i==Alpha?4:(i==Quality||i==Size||i==Sensitivity)?3:2;}
    void resize(float width,float height){w=width;h=height;}
    void resetLayout(){
        const Point initial[PartCount]={{.872f,.738f},{.777f,.718f},{.889f,.532f},{.795f,.523f},
              {.124f,.326f},{.878f,.324f},{.679f,.763f},{.904f,.129f},{.165f,.720f}};
        for(int i=0;i<PartCount;i++)pos[i]=initial[i];
        dirty=true;rejected=false;
    }
    float baseRad(int i)const{return i==Stick?66.f:i==Jump?35.f:i==Pause?22.f:i==Right||i==Left?24.f:29.f;}
    float rad(int i)const{return baseRad(i)*ratio();}
    Point center(int i)const{return {pos[i].x*w,pos[i].y*h};}
    Point menu()const{return {.096f*w,.13f*h};}
    bool near(Point p,Point q,float r)const{return Dist2(p,q)<=r*r;}
    int active(int part)const{
        for(int i=0;i<12;i++)if(fingers[i].id>=0&&fingers[i].part==part)return i;
        return -1;
    }
    int find(int id)const{for(int i=0;i<12;i++)if(fingers[i].id==id)return i;return -1;}
    int hit(Point p)const{
        for(int i=0;i<PartCount;i++)if(near(p,center(i),rad(i)+3))return i;
        return -1;
    }
    void cancel(){
        for(Finger& f:fingers) f=Finger{};
        uiId=-1;selection=-1;move=Point{};look=Point{};rejected=false;
    }
    void go(Zone target){cancel();page=target;nav=-1;}
    Box homeBtn(int n)const{
        const float left=margin(), y=top()+205;
        if(n==0)return {left,y,277,57};
        if(n==1)return {left,y+66,135,46};
        if(n==2)return {left+142,y+66,135,46};
        return {left,y+122,207,41};
    }
    Box setting(int i)const{return {margin()+(w-2*margin()+16)*.5f*(i/4),
        top()+78+57.f*(i%4),(w-2*margin()-16)*.5f,49};}
    Box done()const{return {w*.5f+5,top()+16,96,44};}
    Box reset()const{return {w*.5f-101,top()+16,96,44};}
    Box back()const{return {w-margin()-116,top()+16,116,44};}
    Box layoutBtn()const{return {w-margin()-180,top()+321,180,51};}
    Box testBtn()const{return {margin(),top()+321,174,51};}
    int control(Point p)const{
        if(page==Home){for(int i=0;i<4;i++)if(homeBtn(i).has(p))return i;}
        if(page==Options){
            for(int i=0;i<Count;i++)if(setting(i).has(p))return i;
            if(back().has(p))return Count;
            if(layoutBtn().has(p))return Count+1;
            if(testBtn().has(p))return Count+2;
        }
        if(page==Arrange){if(done().has(p))return 1;if(reset().has(p))return 0;}
        return -1;
    }
    void choose(int i){
        if(i<0)return;
        if(page==Home){
            if(i==0){pending=inLevel?Resume:StartMap;go(Live);}
            if(i==1)go(Options);
            if(i==2)go(Arrange);
            if(i==3){pending=GoMenu;go(Original);}
        }else if(page==Options){
            if(i<Count){cfg[i]=(cfg[i]+1)%choices(i);dirty=true;}
            else if(i==Count)go(Home);
            else if(i==Count+1)go(Arrange);
            else {for(int j=0;j<Count;j++)cfg[j]=State{}.cfg[j];resetLayout();}
        }else if(page==Arrange){
            if(i==1)go(Home);
            else resetLayout();
        }
        pulse=cfg[Buzz]!=0;
    }
    void show(){go(Home);pending=ShowHome;}
    bool down(int id,Point p){
        if(page==Original||id<0||find(id)>=0||uiId!=-1)return false;
        if(page!=Live){
            int k=control(p);
            if(k>=0){selection=k;uiId=id;nav=-1;return true;}
            if(page==Arrange){
                int i=hit(p);
                if(i>=0){dragFrom=p;dragBase=center(i);selection=20+i;uiId=id;}
            }
            return true;
        }
        if(near(p,menu(),26)){show();pulse=cfg[Buzz]!=0;return true;}
        if(!cfg[Pad])return false;
        int part=hit(p);
        if(part<0){
            if(p.x<w*.48f){if(cfg[Style])return false;part=Stick;}
            else part=Camera;
        }
        if(active(part)>=0)return false;
        int slot=find(-1);
        if(slot<0)return false;
        fingers[slot]={id,part,p,p};
        if(part==Stick){
            anchor=cfg[Style]?center(Stick):p;
            motion(id,p);
        }else if(part<Stick)pulse=cfg[Buzz]!=0;
        return true;
    }
    bool valid(int i,Point p)const{
        const float r=baseRad(i)*1.13f;
        if(near(p,menu(),r+28))return false;
        if(p.y<top()+65+r && p.x>w/2-106-r && p.x<w/2+106+r)return false;
        for(int j=0;j<PartCount;j++)if(i!=j&&near(p,center(j),r+baseRad(j)*1.13f+2))return false;
        return true;
    }
    void motion(int id,Point p){
        if(id==uiId && page==Arrange && selection>=20){
            int i=selection-20;
            float r=baseRad(i)*1.13f;
            Point candidate={Limit(dragBase.x+p.x-dragFrom.x,w*.05f+r,w*.95f-r),
                             Limit(dragBase.y+p.y-dragFrom.y,14+r,h-22-r)};
            rejected=!valid(i,candidate);
            if(!rejected){pos[i]={candidate.x/w,candidate.y/h};dirty=true;}
            return;
        }
        int j=find(id);if(j<0)return;
        Finger& f=fingers[j];
        if(f.part==Stick){
            float dx=(p.x-anchor.x)/(rad(Stick)*.70f),dy=(anchor.y-p.y)/(rad(Stick)*.70f);
            float mag=Root(dx*dx+dy*dy);
            float mul=mag>.08f?Limit((mag-.08f)/.92f,0,1)/mag:0;
            move={dx*mul,dy*mul};
        }else if(f.part==Camera){
            float gain=(cfg[Sensitivity]==0?.65f:cfg[Sensitivity]==1?1.f:1.55f);
            look.x+=(p.x-f.at.x)*gain;look.y+=(f.at.y-p.y)*gain;
        }
        f.at=p;
    }
    void up(int id,Point p){
        if(id==uiId){
            int i=selection;
            uiId=-1;selection=-1;rejected=false;
            if(i>=0&&i<20&&control(p)==i)choose(i);
            return;
        }
        int j=find(id); if(j<0)return;
        if(fingers[j].part==Stick)move=Point{};
        fingers[j]=Finger{};
    }
    void navigate(int step){
        int n=page==Home?4:page==Options?Count+3:page==Arrange?2:0;
        if(n)nav=nav<0?(step>0?0:n-1):(nav+n+step)%n;
    }
    const char* label(int i)const{
        switch(i){
            case Frames:return cfg[i]?"60 FPS":"30 FPS";
            case Quality:return cfg[i]==0?"Fast":cfg[i]==1?"Balanced":"High";
            case Style:return cfg[i]?"Fixed":"Floating";
            case Size:return cfg[i]==0?"Small":cfg[i]==1?"Medium":"Large";
            case Alpha:return cfg[i]==0?"40%":cfg[i]==1?"60%":cfg[i]==2?"80%":"100%";
            case Sensitivity:return cfg[i]==0?"Slow":cfg[i]==1?"Normal":"Fast";
            case Buzz:return cfg[i]?"On":"Off";
            case Pad:return cfg[i]?"On":"Off";
            default:return "";
        }
    }
    template<class P> void button(P& p,Box b,const char* text,int id,bool primary=false)const{
        bool lit=selection==id||nav==id;
        p.rect(b,lit?Sky:primary?Lime:0x113661,primary||lit?1.f:.96f);
        p.rect({b.x,b.y,b.w,1},White,.25f);
        p.text(b.x+b.w*.5f,b.y+b.h*.49f,primary?19:14,text,lit||primary?Dark:White,1,true);
    }
    template<class P> void paint(P& p,bool preview=false)const{
        const float m=margin(),t=top();
        if(page==Original)return;
        if(page==Home||page==Options||page==Arrange||preview){
            p.rect({0,0,w,h},Navy,1);p.art();
        }
        if(page==Home){
            // Fade across the left third, including high-contrast custom artwork.
            for(int i=0;i<64;i++){
                float a=1.f-float(i)/64;
                p.rect({w*.009f*i,0,w*.009f,h},Dark,.79f*a);
            }
            for(int i=0;i<3;i++)p.line(m+5+i*10,t+55,m+14+i*10,t+37,6,i==2?Lime:Sky,1);
            p.text(m+47,t+46,12,"M O B I L E    /    1.3",White,1,false);
            p.text(m-3,t+113,79,"DASH",White,1,false);
            p.text(m+2,t+170,23,"E N G I N E",Sky,1,false);
            p.line(m+153,t+170,m+268,t+170,2,Sky,.65f);
            button(p,homeBtn(0),inLevel?"RESUME":"PLAY",0,true);
            for(int i=0;i<2;i++){
                float a=m+237+i*10;
                p.line(a,t+226,a+7,t+233,3,Dark,1);p.line(a+7,t+233,a,t+240,3,Dark,1);
            }
            button(p,homeBtn(1),"Settings",1);
            button(p,homeBtn(2),"Edit pad",2);
            Box b=homeBtn(3);
            p.rect({b.x,b.y,b.w,38},Navy,.88f);
            p.text(b.x+14,b.y+18,13,"Original menu   >",selection==3||nav==3?Lime:White,1,false);
            p.rect({w-m-163,t+29,163,35},Dark,.86f);
            p.disc(w-m-145,t+46,4,Lime,1);
            p.text(w-m-132,t+46,12,label(Frames),White,1,false);
            p.text(w-m-75,t+46,12,label(Quality),Sky,1,false);
            return;
        }
        if(page==Options){
            p.rect({0,0,w,h},Dark,.89f);
            p.rect({m,t+25,5,25},Lime,1);
            p.text(m+17,t+37,24,"SETTINGS",White,1,false);
            button(p,back(),"Done",Count,true);
            const char* titles[Count]={"Frame cap","Quality","Move stick","Control size","Opacity","Look speed","Haptics","Touch pad"};
            for(int i=0;i<Count;i++){
                Box b=setting(i);
                p.rect(b,selection==i||nav==i?Blue:0x153662,.95f);
                p.text(b.x+16,b.y+24,15,titles[i],White,1,false);
                p.text(b.x+b.w-81,b.y+24,15,label(i),Lime,1,true);
                p.text(b.x+b.w-20,b.y+24,16,">",Sky,1,true);
            }
            button(p,testBtn(),"Reset defaults",Count+2);
            button(p,layoutBtn(),"Edit pad",Count+1);
            p.text(w*.5f,t+347,13,"Tap a value to change it",Ice,1,true);
            return;
        }
        bool edit=page==Arrange;
        if(edit){
            p.rect({0,0,w,h},Dark,.61f);
            p.line(w*.48f,t+106,w*.48f,h-30,1,White,.45f);
            button(p,reset(),"Reset",0);
            button(p,done(),"Done",1,true);
            p.text(w*.5f,t+84,14,rejected?"Leave space between controls":"Drag a control to move it",rejected?Lime:White,1,true);
            p.text(w*.33f,h*.55f,13,"MOVE",Sky,1,true);
            p.text(w*.59f,h*.55f,13,"SWIPE TO LOOK",Sky,1,true);
        }
        if(preview&&page==Live){
            p.rect({w*.5f-105,21,210,36},Dark,.88f);
            p.text(w*.5f,39,13,"CONTROL TEST",Lime,1,true);
        }
        Point q=menu();
        p.disc(q.x,q.y,21,Navy,.84f);p.ring(q.x,q.y,21,1,Sky,.9f);
        for(int i=-1;i<=1;i++)p.line(q.x-8,q.y+5*i,q.x+8,q.y+5*i,2,White,1);
        if(!edit && !cfg[Pad])return;
        float a=edit?1.f:opacity();
        const char* labels[Stick]={"JUMP","ACT","DUCK","SPEC","L","R","DRIFT","II"};
        for(int i=0;i<Stick;i++){
            bool pressed=active(i)>=0||selection==20+i;
            Point c=center(i);float r=rad(i);
            Ink k=pressed?Lime:i==Jump?Sky:White;
            p.disc(c.x,c.y,r,pressed?Lime:i==Jump?0x0956BC:Navy,a*.9f);
            p.ring(c.x,c.y,r,2,k,a);
            p.ring(c.x,c.y,r-4,1,k,a*.42f);
            p.text(c.x,c.y,(i==Pause||i==Left||i==Right?16:12)*ratio(),labels[i],pressed?Dark:White,a,true);
        }
        Point c=active(Stick)>=0?anchor:center(Stick);
        float r=rad(Stick);
        p.disc(c.x,c.y,r,Navy,.50f*a);
        p.ring(c.x,c.y,r,2,Ice,a);p.ring(c.x,c.y,r*.68f,1,Sky,a*.6f);
        for(int i=-1;i<=1;i+=2){
            p.line(c.x+i*r*.8f,c.y,c.x+i*r*.93f,c.y,3,White,a);
            p.line(c.x,c.y+i*r*.8f,c.x,c.y+i*r*.93f,3,White,a);
        }
        float kx=c.x+move.x*r*.67f,ky=c.y-move.y*r*.67f;
        p.disc(kx,ky,r*.40f,Blue,a);p.ring(kx,ky,r*.40f,3,Sky,a);
        p.disc(kx,ky,r*.20f,Ice,a);
        int j=active(Camera);
        if(j>=0){
            const Finger& f=fingers[j];
            p.line(f.start.x,f.start.y,f.at.x,f.at.y,2,Sky,a);
            p.ring(f.at.x,f.at.y,18,2,White,a);
        }
    }
};
}
