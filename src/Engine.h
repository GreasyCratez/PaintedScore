// SPDX-License-Identifier: MIT
// The sound of Painted Score. Per voice: a scanner reads the plate and the four drawn lanes at one place ->
// 24 partials (a shared band-limited waveform, narrow-band noise, drift) -> tone tilt -> stereo spread -> envelope.
// All voices: cross-fed echo -> eight-line room -> master and soft peak guard.
#pragma once
#include "mpc_plugin.h"
#include "dsp/math.h"
#include "Plate.h"

namespace ps {
enum Index {
    Volume, Tuning, Direction, Beats, Start, Span, Brush, Photo,
    Attack, Release, Octave, Blur, Tone, Width, Echo, Contrast,
    Ink, PenX, PenY, Undo, Mirror, Invert, Import, Clear, Head, Tile,
    // 0.2.0, all after the plate so 0.1.0 projects keep their meaning
    Wave=Tile+Plate::N, Air, Drift, Stretch, Glide, Space, Touch, Sync, LaneBend,
    Tool, Zoom, ViewX, ViewY, Spot, ViewHead,
    Redo, Copy, Paste, Up, Down, Left, Right, Flip, Glow, Seed, NextPhoto,
    Lane, LaneX, LaneY, Flat, RampUp, RampDown, Hill, Scatter, Smooth,
    LanePoint
};
constexpr int LaneN=32, LaneTop=48;                 // points in a lane, steps in a point
enum { LaneLevel, LanePitch, LaneTone, LaneAir, LaneWave, Lanes };
constexpr int ViewTile=LanePoint+Lanes*LaneN, ViewN=128, Count=ViewTile+ViewN;
// 0.3.1: the picture browser, after everything saved by earlier versions
constexpr int Pick=Count, PickName=Count+1;
// 0.4.0: the PHOTO page: which screenful of names, eight names with a tap each, and the list keys
constexpr int ListRows=8, Shelf=Count+2, RowKey=Shelf+1, RowName=RowKey+ListRows;
constexpr int ShelfPrev=RowName+ListRows, ShelfNext=ShelfPrev+1, Refresh=ShelfNext+1;
// 0.5.0: walking through the folders of every drive
constexpr int FolderUp=Refresh+1, Drives=FolderUp+1, FolderName=Drives+1, AllParams=FolderName+1;
// 0.5.1: a file of the Banks folder on a knob. Outside AllParams, so a program pick leaves it alone.
constexpr int Bank=AllParams;
using Curves=std::array<std::array<uint8_t,LaneN>,Lanes>;
inline Curves neutral() {
    Curves c{};
    for(int l=0;l<Lanes;++l) c[l].fill(l==LanePitch?LaneTop/2:LaneTop);
    for(int i=0;i<LaneN;++i) c[LaneWave][i]=uint8_t(std::lround(24+24*std::sin(i*mpc::dsp::kTwoPi/LaneN)));
    return c;
}

// Eight delay lines feeding each other through a Householder mirror. History is dropped in constant time.
struct Room {
    static constexpr int Ring=16384, N=8;
    float line[N][Ring]{}, damp[N]{}, back[N]{};
    int len[N]{}, write=0, valid=0;
    void prepare(float fs) {
        const float ms[N]={29.7f,37.1f,41.1f,47.9f,56.3f,64.7f,73.1f,83.9f};
        for(int i=0;i<N;++i) {
            len[i]=std::min(Ring-1,int(ms[i]*.001f*fs)|1);
            back[i]=std::pow(10.f,-3.f*len[i]/(fs*4.2f));
        }
        clear();
    }
    void clear() { write=valid=0; for(float& d:damp) d=0; }
    void run(float in,float& l,float& r) {
        float out[N], sum=0;
        for(int i=0;i<N;++i) {
            const float x=valid>=len[i]?line[i][(write-len[i])&(Ring-1)]:0;
            damp[i]+=.42f*(x-damp[i]);
            out[i]=damp[i]*back[i];
            sum+=out[i];
        }
        sum*=.25f;
        for(int i=0;i<N;++i) line[i][write]=(i&2?-in:in)+out[i]-sum;
        write=(write+1)&(Ring-1); valid=std::min(valid+1,Ring);
        l=out[0]-out[2]+out[4]-out[6]; r=out[1]-out[3]+out[5]-out[7];
    }
};

struct Engine {
    static constexpr int ListRows=Plate::H, Step=32, Ring=65536, Tunings=11, Table=512, Mips=5;
    struct Partial {
        uint32_t phase=0, stride=0;
        float amp=0, target=0, pan=0;
        int mip=Mips-1;
    };
    struct Voice {
        Partial p[ListRows];
        int note=-1, channel=0, cell=-1, jump=0;
        unsigned stamp=0;
        float vel=0, env=0, left=0, right=0, pitch=0, air=0, airTo=0;
        double scan=0;
        bool released=false, pedal=false;
    };
    Voice voices[4]{};
    float ratios[Tunings][ListRows]{}, row[ListRows]{}, pan[ListRows]{};
    float delay[2][Ring]{}, s[Ink]{}, x[LaneBend-Wave+1]{};
    float sine[Table+1]{}, wave[Mips][Table+1]{}, next[Mips][Table+1]{};
    float hiss[8]{}, wobble[ListRows]{};
    Room room;
    Curves lanes=neutral();
    int write=0, valid=0, gap=0, head=0, morph=0, shownWave=-1;
    float headAt=-1, fs=44100, level=0, fade=0, bend=1, rise=0, fall=0, smooth=0, slide=1,
          tailL=0, tailR=0, wet=0, hall=0, hissTo=0, hissGain=0, lastPitch=60, lastTuning=-1, lastStretch=-1;
    double speed=0, song=-1;
    uint32_t noise=0x2545F491u, clock=0;
    bool pedal=false;
    unsigned serial=0;
    Engine() {
        using namespace mpc::dsp;
        const int penta[]={0,3,5,7,10}, bright[]={0,2,4,7,9}, major[]={0,2,4,5,7,9,11}, dorian[]={0,2,3,5,7,9,10};
        for(int i=0;i<=Table;++i) sine[i]=std::sin(i*kTwoPi/Table);
        for(int y=0;y<ListRows;++y) {
            ratios[0][y]=float(y+1);
            ratios[1][y]=semitonesToRatio(float(y));
            ratios[2][y]=semitonesToRatio(float(12*(y/5)+penta[y%5]));
            ratios[3][y]=semitonesToRatio(y*0.5f);
            ratios[4][y]=semitonesToRatio(y/6.f);
            ratios[5][y]=semitonesToRatio(float(12*(y/7)+major[y%7]));
            ratios[6][y]=semitonesToRatio(float(12*(y/7)+dorian[y%7]));
            ratios[7][y]=semitonesToRatio(float(12*(y/5)+bright[y%5]));
            ratios[8][y]=semitonesToRatio(float(2*y));
            ratios[9][y]=semitonesToRatio(float(5*y));
            ratios[10][y]=float(2*y+1);
        }
    }
    void reset(float rate) {
        fs=std::clamp(rate,8000.f,192000.f);
        for(auto& v:voices) v=Voice{};
        serial=gap=valid=write=head=0; headAt=-1;
        bend=1; pedal=false; level=tailL=tailR=wet=hall=0;
        fade=1-std::exp(-1/(.002f*fs));
        hissTo=1-std::exp(-mpc::dsp::kTwoPi*45/fs);
        hissGain=std::sqrt((2-hissTo)/hissTo)*1.732f;    // unit loudness after the one-pole
        for(float& h:hiss) h=0;
        room.prepare(fs);
        shownWave=-1; lastTuning=lastStretch=-1; song=-1;
    }
    // One turn of the chosen or drawn waveform, summed from at most 16 harmonics, in five band limits. The live tables
    // glide to it, so drawing while a note is held does not click.
    void shape(int kind) {
        float a[17]{}, b[17]{};                             // sine and cosine parts
        for(int h=1;h<=16;++h) {
            const bool odd=h&1;
            if(kind==0) a[h]=h==1;
            if(kind==1) a[h]=odd?(h%4==1?1.f:-1.f)/(h*h):0;
            if(kind==2) a[h]=odd?1.f/h:0;
            if(kind==3) a[h]=1.f/h;
            if(kind==4) a[h]=h==1?1.f:h==4?.55f:h==9?.4f:h==15?.18f:0;
            if(kind==5) for(int i=0;i<LaneN;++i) {
                const float v=(int(lanes[LaneWave][i])-LaneTop/2)/float(LaneTop/2);
                a[h]+=v*sine[(h*i*(Table/LaneN))&(Table-1)];
                b[h]+=v*sine[(h*i*(Table/LaneN)+Table/4)&(Table-1)];
            }
        }
        float power=0;
        for(int h=1;h<=16;++h) power+=a[h]*a[h]+b[h]*b[h];
        const float gain=power>1e-6f?1/std::sqrt(power):0;
        float sum[Table]{};
        int h=1;
        for(int m=Mips-1;m>=0;--m) {
            for(;h<=(16>>m);++h) if(a[h]!=0 || b[h]!=0)
                for(int i=0;i<Table;++i)
                    sum[i]+=gain*(a[h]*sine[(h*i)&(Table-1)]+b[h]*sine[(h*i+Table/4)&(Table-1)]);
            for(int i=0;i<=Table;++i) next[m][i]=sum[i&(Table-1)];
        }
        if(shownWave<0) std::copy(&next[0][0],&next[0][0]+Mips*(Table+1),&wave[0][0]);
        else morph=48;
        shownWave=kind;
    }
    void tune() {
        if(s[Tuning]==lastTuning && x[Stretch-Wave]==lastStretch) return;
        lastTuning=s[Tuning]; lastStretch=x[Stretch-Wave];
        const float k=lastStretch*.01f;
        for(int y=0;y<ListRows;++y) {
            const float r=ratios[int(lastTuning)][y];
            row[y]=std::fabs(k-1)<.004f?r:std::pow(r,k);
        }
    }
    void controls(float bpm) {
        const float periods[]={.5f,1,2,4,8,16,32,64};
        speed=std::clamp(bpm,20.f,400.f)/(60.0*fs*periods[int(s[Beats])]);
        rise=1/(fs*.001f*s[Attack]);
        fall=1/(fs*.001f*s[Release]);
        smooth=1-std::exp(-1/(fs*.001f*s[Blur]));
        const float ms=x[Glide-Wave];
        slide=ms<1?1.f:1-std::exp(-Step/(fs*.001f*ms*.4f));
        for(int y=0;y<ListRows;++y)
            pan[y]=(y==0?0.f:(y%2?1.f:-1.f))*(.3f+.7f*y/23)*s[Width]*.01f;
        tune();
        if(int(x[0])!=shownWave) shape(int(x[0]));
    }
    // Song position in quarter notes, or negative to let every key start its own pass.
    void follow(double ppq,bool on) {
        const float periods[]={.5f,1,2,4,8,16,32,64};
        song=-1;
        if(!on || s[Direction]==3 || s[Direction]==4) return;
        const double turn=s[Direction]==2?2:1, at=ppq/periods[int(s[Beats])]/turn;
        song=(at-std::floor(at))*turn;
        for(auto& v:voices) v.scan=song;
    }
    void event(const mpc::MidiEvent& e) {
        if(e.isPitchBend()) { bend=mpc::dsp::semitonesToRatio(e.pitchBend()/4096.f); gap=0; }
        if(e.isController() && e.controller()==64) {
            pedal=e.controllerValue()>=64;
            if(!pedal) for(auto& v:voices) if(v.pedal) v.released=true;
        }
        if(e.isAllNotesOff()) {
            pedal=false;
            for(auto& v:voices) v.released=true;
            if(e.controller()==120) reset(fs);
        }
        if(e.isNoteOff()) {
            for(auto& v:voices) if(v.note==e.note() && v.channel==e.channel()) {
                if(pedal) v.pedal=true; else v.released=true;
            }
        }
        if(!e.isNoteOn() || e.note()>127) return;
        Voice* pick=&voices[0];
        for(auto& v:voices) {
            if(v.note==e.note() && v.channel==e.channel()) { pick=&v; break; }
            if(v.note<0 || (pick->note>=0 && (v.released!=pick->released?v.released:v.stamp<pick->stamp))) pick=&v;
        }
        // Smooth the last sample of a stolen voice into the new attack.
        tailL+=pick->left; tailR+=pick->right;
        *pick=Voice{}; pick->note=e.note(); pick->channel=e.channel();
        pick->vel=e.velocity()/127.f; pick->stamp=++serial;
        pick->pitch=slide<1 && serial>1?lastPitch:float(e.note());
        lastPitch=float(e.note());
        pick->scan=std::max(0.0,song);
        for(int y=0;y<ListRows;++y) pick->p[y].phase=uint32_t(y)*2654435769u;
        gap=0;
    }
    float lane(int l,float at) const {              // 0..1, straight lines between the drawn points
        const int i=std::min(int(at),LaneN-2);
        return mpc::dsp::lerp(float(lanes[l][i]),float(lanes[l][i+1]),at-i)*(1.f/LaneTop);
    }
    uint32_t dice() { noise^=noise<<13; noise^=noise>>17; noise^=noise<<5; return noise; }
    // Control rate reads two columns and the lanes. Every partial then glides to its new amplitude.
    void focus(const Plate& a) {
        head=0; headAt=-1;
        unsigned latest=0;
        ++clock;
        if(morph && --morph>=0) {
            const float k=morph?.12f:1.f;
            for(int m=0;m<Mips;++m) for(int i=0;i<=Table;++i) wave[m][i]+=k*(next[m][i]-wave[m][i]);
        }
        const float drift=x[Drift-Wave]*.01f;
        const uint32_t slow=uint32_t(4294967296.0*Step/fs*.13f);
        for(int y=0;y<ListRows;++y) {
            // Each row wanders by itself, all of them lean together a little, like a disc that is not quite true.
            const auto lfo=[&](uint32_t inc,uint32_t at){ return sine[uint32_t(clock*inc+at)>>23]; };
            wobble[y]=drift<=0?1.f:1+drift*(.011f*lfo(slow+slow/9*uint32_t(y%7),uint32_t(y)*2654435769u)+.005f*lfo(slow*5,0));
        }
        for(auto& v:voices) if(v.note>=0) {
            const int dir=int(s[Direction]), start=int(s[Start])-1, span=int(s[Span]);
            double pos=v.scan;
            if(dir==1) pos=1-pos;
            if(dir==2 && pos>1) pos=2-pos;
            if(dir==3) pos=0;
            if(dir==4 && pos>=1) { pos=1; v.released=true; }
            double u=std::clamp(pos,0.0,1.0)*(span-1);
            if(dir==5) {
                const int cell=int(v.scan*span);
                if(cell!=v.cell) { v.cell=cell; v.jump=int(dice()%uint32_t(span)); }
                u=v.jump;
            }
            const int col=(start+int(u))%64;
            const float f=float(u-int(u));
            if(v.stamp>latest) { latest=v.stamp; head=col+1; headAt=col+f; }
            const float at=std::min((col+f)*(31.f/63),31.f);
            const float reach=(lane(LanePitch,at)-.5f)*2*x[LaneBend-Wave];
            v.pitch+=slide*(v.note-v.pitch);
            const float root=440*mpc::dsp::semitonesToRatio(v.pitch-69+reach+12*s[Octave])*bend;
            const float open=s[Tone]*.01f*lane(LaneTone,at)*(1-x[Touch-Wave]*.01f*(1-v.vel));
            const float loud=lane(LaneLevel,at);
            v.airTo=x[Air-Wave]*.01f*lane(LaneAir,at);
            float power=0;
            for(int y=0;y<ListRows;++y) {
                Partial& p=v.p[y];
                const float hz=root*row[y]*wobble[y];
                const float norm=std::min(.48f,hz/fs);
                p.stride=uint32_t(norm*4294967296.0);
                p.mip=norm<.0287f?0:norm<.0575f?1:norm<.115f?2:norm<.23f?3:4;
                float brightness=mpc::dsp::lerp(float(a.at(col,y)),float(a.at((col+1)%64,y)),f)/3;
                brightness*=1-s[Contrast]*.01f*(1-brightness);
                const float tilt=y*(1-open)*.32f;
                p.target=brightness/(1+tilt*tilt)*std::clamp((.48f-norm)*25,0.f,1.f);
                power+=p.target*p.target;
            }
            const float gain=loud/std::sqrt(std::max(1.f,power));
            for(auto& p:v.p) p.target*=gain;
        }
    }
    void sample(const Plate& a,float& outL,float& outR) {
        if(gap==0) { focus(a); gap=Step; }
        --gap;
        float l=tailL,r=tailR;
        tailL*=1-fade; tailR*=1-fade;
        if(x[Air-Wave]>0) {
            // Eight slow noises. Multiplying a sine by one turns it into a band of breath at the same pitch.
            for(float& h:hiss) h+=hissTo*(int32_t(dice())*4.6566e-10f-h);
        }
        for(auto& v:voices) if(v.note>=0) {
            if(v.released) v.env-=fall;
            else v.env=std::min(v.env+rise,1.f);
            if(v.env<=0) { v=Voice{}; continue; }
            v.air+=fade*(v.airTo-v.air);
            float breath[8];
            const float dry=1-v.air, husk=v.air*(2-v.air)*hissGain;
            for(int i=0;i<8;++i) breath[i]=dry+husk*hiss[i];
            float mid=0,side=0;
            for(int y=0;y<ListRows;++y) {
                auto& p=v.p[y];
                p.phase+=p.stride;
                p.amp+=smooth*(p.target-p.amp);
                if(p.amp<.000001f) continue;
                const float* w=wave[p.mip]+(p.phase>>23);
                const float frac=float(p.phase&8388607u)*(1.f/8388608.f);
                const float z=(w[0]+frac*(w[1]-w[0]))*p.amp*breath[y&7];
                p.pan+=fade*(pan[y]-p.pan);
                mid+=z; side+=z*p.pan;
            }
            v.left=(mid+side)*v.vel*v.env;
            v.right=(mid-side)*v.vel*v.env;
            l+=v.left; r+=v.right;
            if(s[Direction]!=3) v.scan+=speed;
            const double end=s[Direction]==2?2:1;
            if(s[Direction]==4) v.scan=std::min(v.scan,1.);
            else if(v.scan>=end) v.scan-=end;
        }
        if(song>=0) { song+=speed; const double end=s[Direction]==2?2:1; if(song>=end) song-=end; }
        // Cross-fed tape-like stereo repeats. A validity counter clears history in constant time.
        const int dl=int(.231f*fs),dr=int(.317f*fs);
        const float el=valid>=dl?delay[0][(write-dl)&(Ring-1)]:0;
        const float er=valid>=dr?delay[1][(write-dr)&(Ring-1)]:0;
        delay[0][write]=l+.48f*er; delay[1][write]=r+.48f*el;
        write=(write+1)&(Ring-1); valid=std::min(valid+1,Ring);
        wet+=fade*(s[Echo]*.01f-wet);
        level+=fade*(s[Volume]*.00345f-level);
        l+=wet*er; r+=wet*el;
        hall+=fade*(x[Space-Wave]*.01f-hall);
        if(hall>1e-4f || x[Space-Wave]>0) {
            float a1,b1;
            room.run((l+r)*.5f,a1,b1);
            l+=hall*.42f*a1; r+=hall*.42f*b1;
        } else if(room.valid) room.clear();
        outL=.95f*mpc::dsp::fastTanh(level*l);
        outR=.95f*mpc::dsp::fastTanh(level*r);
    }
};
} // namespace ps
