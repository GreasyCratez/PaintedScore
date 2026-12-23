// SPDX-License-Identifier: MIT
// Programs 15 to 64 (0.3.0). Each one is a small drawing: paint() inks the plate, lanes() bends the five curves.
// Programs 1 to 14 stay in PaintedScore.cpp. Append new ones at the end: a program's number is its address on the MPC.
#pragma once
#include "Engine.h"
#include <initializer_list>

namespace ps {
struct Score {
    const char* name;
    float s[Ink];                       // Volume Tuning Scan Beats Start Length Brush Photo | Attack Release Octave Blur Tone Width Echo Contrast
    float x[LaneBend-Wave+1];           // Wave Air Drift Stretch Glide Space Touch Follow Bend
    void (*paint)(Plate&);
    void (*lanes)(Curves&);
};

namespace art {
constexpr float Turn=6.2831853f;
using Rows=std::initializer_list<int>;
inline void hold(Plate& a,int x0,int x1,Rows rows,int ink) { for(int x=x0;x<=x1;++x) for(int y:rows) a.lift(x,y,ink); }
// A mark that fades through the three inks over n columns.
inline void ping(Plate& a,int x,int y,int n,int ink=3) {
    for(int i=0;i<n;++i) a.lift((x+i)%64,y,std::max(1,ink-i*3/n));
}
// Harmonic body: strong fundamental, weaker rows above it.
inline void body(Plate& a,int x0,int x1,int top) {
    for(int x=x0;x<=x1;++x) for(int y=0;y<top;++y) a.lift(x,y,y==0?3:y<4?2:1);
}
// A bright hump of rows, the way a throat or a filter peak picks out harmonics.
inline void hump(Plate& a,int x,float centre,float half,int ink=3) {
    for(int y=0;y<Plate::H;++y) {
        const float d=std::fabs(y-centre)/half;
        if(d<1) a.lift(x,y,std::max(1,int(std::lround(ink*(1-d*d)))));
    }
}
inline int sway(float t,float mid,float reach,float turns,float at=0) {
    return int(std::lround(mid+reach*std::sin(Turn*(t*turns+at))));
}
inline float frac(float v) { return v-std::floor(v); }
template<class F> void curve(Curves& c,int lane,F f) {
    for(int i=0;i<LaneN;++i) c[lane][i]=uint8_t(std::lround(std::clamp(float(f(i/float(LaneN-1))),0.f,1.f)*LaneTop));
}
template<class F> void cycle(Curves& c,F f) {       // the drawn waveform: one turn without a repeated end point
    for(int i=0;i<LaneN;++i) c[LaneWave][i]=uint8_t(std::lround(std::clamp(.5f+.5f*float(f(i/float(LaneN))),0.f,1.f)*LaneTop));
}
// Semitone steps on the Pitch lane. Bend is the program's reach, so the steps land in tune when 24/bend is whole.
inline void riff(Curves& c,Rows notes,int bend) {
    const int n=int(notes.size());
    for(int i=0;i<LaneN;++i) c[LanePitch][i]=uint8_t(std::clamp(LaneTop/2+notes.begin()[i*n/LaneN]*(LaneTop/2)/bend,0,LaneTop));
}
inline void fade(Curves& c,float loud,float tone) {  // struck and plucked sounds
    curve(c,LaneLevel,[=](float t){ return std::exp(-loud*t); });
    curve(c,LaneTone,[=](float t){ return std::exp(-tone*t); });
}
inline void vibrato(Curves& c,float turns,float depth) {
    curve(c,LanePitch,[=](float t){ return .5f+.5f*depth*std::sin(Turn*turns*t); });
}
inline void plain(Curves&) {}
}  // namespace art

inline const std::vector<Score>& scores() {
    using namespace art;
    static const std::vector<Score> all={
        // ---- bass -------------------------------------------------------------------------------------------------
        {"Tar Pit Bass",{100,0,4,3,1,64,0,1, 3,160,-2,5,64,14,0,10},{3,0,0,100,0,0,60,0,12},
            [](Plate& a){ body(a,0,63,3); for(int y=3;y<14;++y) ping(a,0,y,40-2*y); },
            [](Curves& c){ fade(c,2.2f,1.6f); }},
        {"Rubber Reel",{90,0,3,3,1,64,0,1, 4,120,-2,6,70,10,0,0},{5,0,14,100,95,0,40,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,63,{1},1); hold(a,20,63,{2},1); hold(a,40,63,{3,4},2); },
            [](Curves& c){ cycle(c,[](float t){ return .8f*std::sin(Turn*t)+.35f*std::sin(Turn*2*t+.9f)+.18f*std::sin(Turn*3*t); }); }},
        {"Acid Etching",{82,0,0,3,1,64,0,1, 3,90,-2,4,86,12,16,0},{0,0,0,100,0,0,45,1,12},
            [](Plate& a){ body(a,0,63,18); for(int k=0;k<16;++k) for(int y=0;y<24;++y) if(k%4!=2) a.put(k*4+3,y,0); },
            [](Curves& c){ riff(c,{0,0,12,0,3,0,-2,0,0,12,0,7,0,3,5,-2},12);
                           curve(c,LaneTone,[](float t){ return (.55f+.45f*std::sin(Turn*t))*(1-.6f*frac(t*8)); }); }},
        {"Sub Lantern",{98,0,3,3,1,64,0,1, 8,240,-2,20,60,0,0,0},{0,0,8,100,60,0,20,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,63,{1},2); hold(a,32,63,{2},1); }, plain},
        {"Growl Plate",{55,0,2,0,1,64,0,1, 5,140,-2,7,100,34,0,0},{0,0,20,100,40,0,40,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); for(int x=0;x<64;++x) { hump(a,x,2+x*.26f,3.4f); hump(a,x,20-x*.12f,1.8f,2); } }, plain},
        {"Half Step Dub",{67,10,0,4,1,64,0,1, 5,160,-2,5,100,26,14,0},{0,0,10,100,50,8,30,1,12},
            [](Plate& a){ body(a,0,63,20); },
            [](Curves& c){ riff(c,{0,0,0,0,0,0,1,1},12);
                           curve(c,LaneTone,[](float t){ const int part=std::min(3,int(t*4)); const float n[]={2,3,4,1};
                               return .12f+.88f*(.5f-.5f*std::cos(Turn*n[part]*frac(t*4))); }); }},
        {"Upright Shadow",{100,0,4,3,1,64,0,1, 4,220,-2,8,62,16,0,12},{1,30,10,100,0,14,55,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); ping(a,0,1,60,3); ping(a,0,2,40,2); ping(a,0,4,9); ping(a,0,7,5); },
            [](Curves& c){ fade(c,1.5f,.6f); curve(c,LaneAir,[](float t){ return std::exp(-14*t); });
                           curve(c,LanePitch,[](float t){ return .5f+.03f*std::exp(-20*t); }); }},
        {"Octave Ferry",{89,0,0,2,1,64,0,1, 3,130,-2,4,74,22,12,0},{2,0,0,100,0,0,45,1,12},
            [](Plate& a){ for(int k=0;k<8;++k) { const int y=k%2; hold(a,k*8,k*8+5,{y},3); ping(a,k*8,y?3:2,5,2); } },
            [](Curves& c){ curve(c,LaneTone,[](float t){ return .6f+.4f*std::cos(Turn*t); }); }},

        // ---- keys and plucks --------------------------------------------------------------------------------------
        {"Felt Tines",{100,0,4,4,1,64,0,1, 3,420,-1,6,80,46,10,0},{0,0,12,100,0,22,70,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); ping(a,0,1,50,1); ping(a,0,3,22,2); ping(a,0,13,5,2); },
            [](Curves& c){ fade(c,3.2f,.8f); }},
        {"Ink Marimba",{100,0,4,2,1,64,0,1, 2,260,-1,3,90,40,12,0},{0,0,0,100,0,26,40,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); ping(a,0,3,28); ping(a,0,9,10,3); },
            [](Curves& c){ fade(c,3.2f,1.f); }},
        {"Music Box Film",{97,0,4,3,1,64,0,1, 2,900,1,2,78,70,26,0},{0,0,26,101,0,40,35,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); ping(a,0,2,30,2); ping(a,0,5,18,2); ping(a,0,10,8,1); },
            [](Curves& c){ fade(c,3.6f,1.f); }},
        {"Broken Clavier",{100,0,4,3,1,64,0,1, 2,110,-1,3,92,30,8,24},{3,0,22,100,0,8,60,0,12},
            [](Plate& a){ ping(a,0,0,64); ping(a,0,2,38,2); ping(a,0,4,26,3); ping(a,0,6,14,2); },
            [](Curves& c){ fade(c,3.f,2.2f); }},
        {"Cathedral Keys",{62,0,2,5,1,64,0,1, 24,900,-1,30,72,42,0,0},{0,0,24,100,0,40,15,0,12},
            [](Plate& a){ hold(a,0,63,{0,1},3); hold(a,0,63,{2,3},2); hold(a,16,63,{5},2); hold(a,30,63,{7,11},2); hold(a,46,63,{15},1); }, plain},
        {"Drawbar Study",{64,0,3,3,17,64,0,1, 5,90,-1,8,94,30,0,0},{0,0,30,100,0,18,0,0,12},
            // Eight registrations side by side. Turn Start to change stops.
            [](Plate& a){ const Rows stop[]={{0,1},{0,1,2},{0,1,2,3},{0,1,2,5},{0,3,7},{0,1,2,3,5,7},{0,2,4,9},{0,1,2,3,4,5,7,9,11,15}};
                for(int k=0;k<8;++k) { hold(a,k*8,k*8+7,stop[k],k<3?3:2); hold(a,k*8,k*8+7,{0},3); } }, plain},
        {"Koto Negative",{100,0,4,3,1,64,0,1, 2,300,-1,3,94,44,18,8},{0,0,0,100,0,24,60,0,2},
            [](Plate& a){ for(int y=0;y<16;++y) if(y!=4 && y!=9) ping(a,0,y,60-3*y,y%3==1?2:3); },
            [](Curves& c){ fade(c,3.8f,1.9f); curve(c,LanePitch,[](float t){ return .5f+.32f*std::exp(-26*t)+.05f*std::sin(Turn*7*t)*t; }); }},
        {"Glass Kalimba",{100,0,4,2,1,64,0,1, 2,520,0,2,82,60,24,0},{0,6,8,122,0,34,45,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); ping(a,0,4,14,3); ping(a,0,7,7,2); ping(a,0,2,20,1); },
            [](Curves& c){ fade(c,2.6f,.8f); curve(c,LaneAir,[](float t){ return std::exp(-18*t); }); }},
        {"Dulcimer Rain",{78,0,0,2,1,64,0,1, 2,480,0,3,86,82,30,10},{0,0,16,100,0,38,40,0,12},
            [](Plate& a){ for(int k=0;k<8;++k) { ping(a,k*8,0,8); ping(a,k*8,1,7,2); ping(a,k*8,2+k%4,6,3); ping(a,k*8,7+(k*5)%8,4,2); } },
            [](Curves& c){ curve(c,LaneLevel,[](float t){ return 1-.7f*frac(t*7.9f); }); }},
        {"Vibes in Fog",{100,0,4,4,1,64,0,1, 3,1100,0,5,76,70,16,0},{0,0,0,100,0,56,50,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); ping(a,0,3,34,2); ping(a,0,9,8,2); },
            [](Curves& c){ curve(c,LaneLevel,[](float t){ return std::exp(-2.4f*t)*(.72f+.28f*std::cos(Turn*10*t)); }); }},

        // ---- leads ------------------------------------------------------------------------------------------------
        {"Whistler",{68,0,0,1,1,64,0,1, 40,260,0,20,60,18,30,0},{0,26,10,100,70,34,20,0,1},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,63,{1},1); }, [](Curves& c){ vibrato(c,3,.24f); }},
        {"Reed Lantern",{64,0,2,2,1,64,0,1, 18,200,-1,12,72,24,22,0},{3,5,14,100,45,22,45,0,1},
            [](Plate& a){ hold(a,0,63,{0},3); for(int x=0;x<64;++x) { a.lift(x,2,1+(x/16)%2); a.lift(x,sway(x/63.f,5,1.4f,1),1); } },
            [](Curves& c){ vibrato(c,5,.2f); }},
        {"Square Moon",{53,1,2,3,1,64,0,1, 6,220,0,8,100,48,28,0},{2,0,24,100,80,18,30,0,1},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,63,{12},1); }, [](Curves& c){ vibrato(c,10,.16f); }},
        {"Drawn Voice",{57,0,2,4,1,64,0,1, 45,260,-1,40,100,30,18,0},{0,10,30,100,90,28,20,0,1},
            [](Plate& a){ // ah, oh, ee, oo: two throat peaks slide between four vowels
                const float one[]={5.5f,3.4f,1.f,1.2f,1.2f}, two[]={9.f,6.f,17.f,5.f,5.f};
                for(int x=0;x<64;++x) { const float t=x/16.f; const int k=int(t); const float f=std::min(1.f,frac(t)*1.6f);
                    a.lift(x,0,2); hump(a,x,one[k]+f*(one[k+1]-one[k]),2.6f); hump(a,x,two[k]+f*(two[k+1]-two[k]),2.2f,2); } },
            [](Curves& c){ vibrato(c,18.5f,.14f); }},
        {"Siren Thread",{52,10,2,3,1,64,0,1, 30,500,-1,10,64,40,38,0},{1,0,20,100,120,36,20,0,7},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,63,{1},2); hold(a,24,63,{3},1); },
            [](Curves& c){ curve(c,LanePitch,[](float t){ return .5f+.5f*t*t*(3-2*t); }); curve(c,LaneTone,[](float t){ return .4f+.6f*t; }); }},
        {"Fifth Ladder",{62,1,2,3,1,64,0,1, 5,180,-1,6,90,38,20,0},{3,0,34,100,30,14,40,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,63,{7},2); for(int x=0;x<64;++x) a.lift(x,x/8%2?12:19,1); }, plain},

        // ---- pads and choirs --------------------------------------------------------------------------------------
        {"Velvet Emulsion",{68,6,2,5,1,64,0,1, 520,1900,-1,120,82,86,18,0},{1,8,46,100,0,48,20,0,12},
            [](Plate& a){ hold(a,0,63,{0,4},3); hold(a,0,63,{9},2); for(int x=0;x<64;++x) { const float t=x/63.f;
                a.lift(x,13,1+int(1.9f*std::sin(t*3.14f))); if(x>14) a.lift(x,8,2); if(x>34) a.lift(x,15,2); } },
            [](Curves& c){ curve(c,LaneTone,[](float t){ return .35f+.65f*t; }); }},
        {"Aurora Strip",{34,0,2,6,1,64,0,1, 700,2400,-1,140,100,100,34,0},{0,14,40,100,0,58,0,0,12},
            [](Plate& a){ hold(a,0,63,{0},2); for(int x=0;x<64;++x) for(int k=0;k<4;++k) { const float t=x/63.f;
                const int y=sway(t,6+k*4.f,2.8f,1+k*.5f,k*.23f); a.lift(x,y,3-k/2); a.lift(x,y+1,1); } }, plain},
        {"Tide Chart",{82,7,0,5,1,64,0,1, 380,1800,-1,90,86,92,20,0},{1,58,30,100,0,60,0,0,12},
            [](Plate& a){ hold(a,0,63,{0,3},3); for(int x=0;x<64;++x) { a.lift(x,sway(x/64.f,8,2.4f,2),2); a.lift(x,sway(x/64.f,14,3,1,.3f),2); } },
            [](Curves& c){ curve(c,LaneAir,[](float t){ return .5f+.5f*std::cos(Turn*2*t); });
                           curve(c,LaneLevel,[](float t){ return .7f-.3f*std::cos(Turn*2*t); }); }},
        {"Blue Hour",{67,5,2,6,1,64,0,1, 460,2100,-1,130,74,84,26,0},{1,4,38,100,0,52,20,0,12},
            [](Plate& a){ hold(a,0,63,{0,4},3); hold(a,0,63,{6,9},2); hold(a,18,46,{13},2); hold(a,30,63,{15,18},1); a.glow();
                for(int x=0;x<64;++x) for(int y:{1,3,5,7,8,10,12,14,16,17,19}) if(y!=13) a.put(x,y,0); },
            [](Curves& c){ curve(c,LaneTone,[](float t){ return .5f+.5f*std::sin(3.14f*t); }); }},
        {"Gauze Choir",{43,0,2,5,1,64,0,1, 340,1300,-1,80,100,88,14,0},{0,34,64,100,70,46,15,0,1},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,63,{1},2); for(int x=0;x<64;++x) { const float t=x/63.f;
                hump(a,x,4+1.8f*std::sin(Turn*t),2.4f); hump(a,x,12-3*t,2.f,2); a.lift(x,20,1); } },
            [](Curves& c){ vibrato(c,14,.1f); }},
        {"Frozen Lake",{51,8,2,7,1,64,0,1, 900,3200,-1,200,66,100,40,0},{4,10,28,100,0,72,0,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,24,{6},2); hold(a,16,48,{4,9},2); hold(a,38,63,{7,11},2); hold(a,50,63,{14},1); }, plain},
        {"Sepia Strings",{51,0,2,4,1,64,0,1, 190,620,-1,40,78,72,10,0},{0,3,78,100,0,34,45,0,1},
            [](Plate& a){ body(a,0,63,24); for(int x=0;x<64;++x) for(int y=6;y<24;++y) if((x+y*5)%11<3) a.put(x,y,0); },
            [](Curves& c){ vibrato(c,12,.12f); }},
        {"Four Windows",{61,1,0,6,1,64,0,1, 160,900,-1,60,84,80,22,0},{1,0,30,100,0,44,25,1,12},
            // i, VI, III, VII over the held key. Hold one note, hear four chords.
            [](Plate& a){ hold(a,0,15,{0,7,12,15},3); hold(a,16,31,{0,8,12,15},3); hold(a,32,47,{3,7,10,15},3); hold(a,48,63,{2,5,10,17},3);
                for(int k=0;k<4;++k) ping(a,k*16+8,19+(k&1)*3-(k==1?3:0),8,2); }, plain},
        {"Slow Eclipse",{50,3,2,6,1,64,0,1, 800,2800,-1,160,88,100,30,0},{0,20,36,100,0,66,0,0,12},
            [](Plate& a){ a.ring(6,2,57,21,2,0); a.ring(18,7,45,16,3,0); a.lift(31,12,3); a.lift(32,12,3); a.glow(); hold(a,0,63,{0},2); }, plain},
        {"Copper Haze",{48,10,2,5,1,64,0,1, 280,1500,0,70,84,74,16,12},{1,16,70,100,0,40,30,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); for(int x=0;x<64;++x) for(int y=1;y<12;++y) { const float v=std::sin(Turn*(x*(1+y%3)/64.f+y*.37f)); if(v>-.2f) a.lift(x,y,v>.7f?3:v>.3f?2:1); } }, plain},
        {"Long Exposure",{74,0,2,7,1,64,0,1, 600,2600,-2,180,100,66,24,0},{0,6,44,100,0,54,0,0,12},
            [](Plate& a){ for(int y=0;y<24;++y) { const int from=y*5/2; hold(a,from,std::min(63,from+14+y),{y},y%2?2:3); } hold(a,0,63,{0},2); }, plain},
        {"Salt Flat",{47,9,2,6,1,64,0,1, 420,2200,-1,110,92,40,20,0},{0,0,64,100,0,18,15,0,12},
            [](Plate& a){ hold(a,0,63,{0},3); hold(a,0,40,{2},2); hold(a,12,63,{4},2); hold(a,26,54,{3},2); hold(a,44,63,{6,8},1); hold(a,0,14,{9},1); }, plain},

        // ---- sequences --------------------------------------------------------------------------------------------
        {"Tape Arcade",{83,7,0,2,1,64,0,1, 2,160,0,2,100,64,26,0},{2,0,18,100,0,10,30,1,12},
            [](Plate& a){ const int n[]={0,2,5,7,10,7,5,2,1,3,5,8,10,8,5,3}; for(int k=0;k<16;++k) ping(a,k*4,n[k],3); }, plain},
        {"Clockmaker",{69,6,0,3,1,64,0,1, 2,300,0,3,92,54,30,0},{0,0,0,100,0,30,30,1,12},
            [](Plate& a){ for(int k=0;k<4;++k) ping(a,k*16,0,10); for(int k=0;k<6;++k) ping(a,k*32/3,7+(k%3)*2,5,3);
                for(int k=0;k<10;++k) ping(a,k*32/5,16+(k*3)%5,3,2); }, plain},
        {"Paper Trail",{70,2,2,3,1,64,0,1, 3,260,-1,4,96,72,34,0},{1,0,12,100,0,24,35,1,12},
            [](Plate& a){ const int n[]={0,3,5,6,8,10,11,13,10,8,11,13,15,13,16,18}; for(int k=0;k<16;++k) if(k%5!=4) { ping(a,k*4,n[k],4); a.lift(k*4,n[k]+5,1); } }, plain},
        {"Gamelan Window",{54,2,0,4,1,64,0,1, 2,1300,0,2,90,90,18,0},{4,0,6,108,0,46,40,1,12},
            [](Plate& a){ const int hi[]={10,12,11,13,10,11,13,12}, lo[]={5,7,6,8}; for(int k=0;k<8;++k) { ping(a,k*8,hi[k],6,2); ping(a,k*8+4,hi[(k+3)%8]-1,4,2); }
                for(int k=0;k<4;++k) ping(a,k*16,lo[k],12); ping(a,0,0,40); }, plain},
        {"Stepwell",{50,8,0,4,1,64,0,1, 4,520,0,6,90,88,36,0},{1,0,20,100,0,38,20,1,12},
            [](Plate& a){ for(int k=0;k<16;++k) { ping(a,k*4,11-k%8,6); ping(a,k*4+2,15-(k*3)%7,3,2); } hold(a,0,63,{0},1); }, plain},
        {"Morse Harbor",{73,0,0,3,1,64,0,1, 2,240,0,2,100,50,44,0},{0,0,10,100,0,42,20,1,12},
            [](Plate& a){ const char* code="1.1.1...111.111.111...1.1.1.....1.111...11111...1.1.111.1.......";
                for(int x=0;x<64;++x) if(code[x]=='1') { a.put(x,0,3); a.put(x,2,2); a.put(x,x<32?4:5,1); } }, plain},
        {"Kite Arp",{64,5,0,3,1,56,0,1, 2,340,0,3,94,46,32,0},{0,0,14,100,0,34,30,0,12},
            // Seven steps on a four-beat pass: it leans against the bar.
            [](Plate& a){ const int n[]={0,4,7,9,11,13,9}; for(int k=0;k<7;++k) { ping(a,k*8,n[k],7); ping(a,k*8+4,n[(k+2)%7]+7,3,2); } }, plain},
        {"Rain Gauge",{45,7,5,3,1,64,0,1, 3,900,0,4,100,100,40,0},{0,0,0,100,0,58,20,0,12},
            [](Plate& a){ for(int k=0;k<32;++k) a.lift(k*2,(k*7)%19,3-k%2); for(int k=0;k<16;++k) a.lift(k*4+1,(k*5)%11,2); }, plain},
        {"Midnight Loom",{100,1,0,4,1,64,0,1, 3,200,-1,4,88,70,24,0},{3,0,16,100,0,20,45,1,12},
            [](Plate& a){ const int bass[]={0,0,3,5}, top[]={12,15,19,15,14,15,19,22,12,15,20,15,17,20,19,14};
                for(int k=0;k<4;++k) { ping(a,k*16,bass[k],7); ping(a,k*16+10,bass[k],4,2); } for(int k=0;k<16;++k) ping(a,k*4,top[k],3,2); },
            [](Curves& c){ curve(c,LaneTone,[](float t){ return .55f-.35f*std::cos(Turn*t); }); }},
        {"Pulse Gate",{77,6,0,3,1,64,0,1, 4,280,-1,3,84,80,22,0},{3,0,48,100,0,28,20,1,12},
            [](Plate& a){ const char* gate="1.11.11.1.11.111"; for(int k=0;k<16;++k) if(gate[k]=='1') { hold(a,k*4,k*4+2,{0,4},3); hold(a,k*4,k*4+2,{9,k<8?11:13},2); } },
            [](Curves& c){ curve(c,LaneTone,[](float t){ return .25f+.75f*t; }); }},

        // ---- textures and effects ---------------------------------------------------------------------------------
        {"Falling Satellite",{51,10,4,4,1,64,0,1, 4,1200,1,6,92,90,50,0},{0,8,20,100,0,60,0,0,24},
            [](Plate& a){ hold(a,0,63,{0},3); for(int x=0;x<64;++x) { if(x%4<2) a.lift(x,2,2); if(x%6<3) a.lift(x,5,1); } },
            [](Curves& c){ curve(c,LanePitch,[](float t){ return std::max(0.f,.95f-.95f*std::sqrt(t))+.02f*std::sin(Turn*15*t); });
                           curve(c,LaneLevel,[](float t){ return 1-.75f*t; }); }},
        {"Radio Weather",{53,3,5,2,1,64,0,1, 60,1100,0,14,90,100,38,0},{4,55,90,330,0,46,0,0,6},
            [](Plate& a){ for(int x=0;x<64;++x) { a.lift(x,(x*7)%23,3); a.lift(x,(x*x+3)%24,2); if(x%5==0) a.lift(x,3,3); } },
            [](Curves& c){ curve(c,LaneAir,[](float t){ return frac(t*7.3f)>.4f?1.f:.1f; });
                           curve(c,LanePitch,[](float t){ return .5f+.4f*std::sin(37*t*t+9*t); }); }},
        {"Riser Sheet",{78,0,4,5,1,64,0,1, 400,1500,-1,20,100,100,26,0},{0,60,30,100,0,44,0,1,12},
            [](Plate& a){ for(int x=0;x<64;++x) for(int y=0;y<=x*23/63;++y) a.lift(x,y,y>x*23/63-3?3:1); },
            [](Curves& c){ curve(c,LanePitch,[](float t){ return t; }); curve(c,LaneLevel,[](float t){ return .25f+.75f*t; });
                           curve(c,LaneAir,[](float t){ return .2f+.8f*t; }); }},
        {"Insect Slide",{51,4,2,2,1,64,0,1, 20,700,2,3,100,100,34,0},{4,22,50,300,0,40,0,0,5},
            [](Plate& a){ for(int x=0;x<64;++x) { if(x%4<2 && x%24<16) a.lift(x,4+(x/8)%5,3); if(x%6<2) a.lift(x,17-(x/12),2); if(x%16>12) a.lift(x,22,3); } },
            [](Curves& c){ curve(c,LanePitch,[](float t){ return .5f+.45f*std::sin(Turn*3*t)*(1-t); }); }},
    };
    return all;
}
} // namespace ps
