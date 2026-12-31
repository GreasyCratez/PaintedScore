// Painted Score • GreasyCratez • SPDX-License-Identifier: MIT
// XY strokes or reduced photo -> packed score -> per-key scanner -> stereo additive bank
// -> attack/release -> cross-fed delay -> room -> smoothed master and soft peak guard.
// The DRAW page looks at the plate through a window (Zoom, View X, View Y). The LANES page draws curves that the same
// scanner reads: loudness, pitch, tone and air along the plate, and the waveform every row plays.
#include "gc_preset_report.h"
#include "Engine.h"
#include "Presets.h"
#include "Photos.h"

using namespace ps;
class PaintedScore : public mpc::Plugin {
    static mpc::PluginInfo identity() {
        mpc::PluginInfo i;
        i.name="Painted Score"; i.vendor="GreasyCratez";
        i.uniqueId=MPC_FOURCC('G','e','M','a'); // GeMa
        i.isInstrument=true; i.numInputs=0; i.numOutputs=2; i.version = 5010;
        return i;
    }
    // Everything a finger can change, so one Undo covers the plate and the lanes.
    struct Sheet { Plate plate; Curves lanes=neutral(); };
    static constexpr int Depth=24, Keys=(Clear-Undo+1)+(NextPhoto-Redo+1)+(Smooth-Flat+1)+ListRows+5;
    Engine synth;
    Photos photos;
    Plate clip;
    Sheet now, base, past[Depth], future[Depth];
    int pastEnd=0, pastN=0, futureN=0, clipW=0, clipH=0;
    bool keys[Keys]{};
    std::atomic<bool> restart{true};
    std::atomic<float> rate{44100};
    std::atomic<unsigned> pen{0};
    struct Stroke { int axis=0, wait=0, idle=0, x0=0, y0=0, x=0, y=0; float px=0, py=0; } ink, bar;
    int seenZoom=0, seenX=0, seenY=0, touchedX=-1, touchedY=0;
    int refresh=0, quiet=0, seenShelf=0, opened=0;
    // What the screen still has to be told, oldest request first within each group.
    struct Queue { bool dirty[Plate::N]{}; int n=0, at=0; } tiles, points, view;
    uint32_t rng=0x9E3779B9u;
    static int keyParam(int k) {
        const int a=Clear-Undo+1, b=a+NextPhoto-Redo+1;
        const int c=b+Smooth-Flat+1;
        return k<a?Undo+k:k<b?Redo+k-a:k<c?Flat+k-b:k<c+ListRows?RowKey+k-c:ShelfPrev+k-c-ListRows;
    }
public:
    PaintedScore():mpc::Plugin(identity()) {
        using namespace mpc;
        // Performance, then the region and drawing tools.
        addParam(intParam("volume","Volume",0,100,80,"%"));
        addParam(choiceParam("tuning","Tuning",{"Harmonic","Chromatic","Minor 5","24 EDO","72 EDO",
                                                "Major","Dorian","Major 5","Whole","Fourths","Odd"}));
        addParam(choiceParam("direction","Scan",{"Forward","Reverse","Bounce","Freeze","Once","Random"}));
        addParam(choiceParam("beats","Beats",{"1/2","1","2","4","8","16","32","64"},4));
        addParam(intParam("start","Start",1,64,1));
        addParam(intParam("span","Length",1,64,64));
        addParam(choiceParam("brush","Brush",{"Fine","Wide","Triad","Dash","Fat","Soft","Octave"}));
        addParam(intParam("photo","Photo",1,8,1));
        // Voice contour, pitch, amplitude glide, high-row rolloff, stereo, delay and ink response.
        addParam(logParam("attack","Attack",2,2000,36,"ms",0));
        addParam(logParam("release","Release",12,4000,670,"ms",0));
        addParam(intParam("octave","Octave",-2,2,-1));
        addParam(logParam("blur","Blur",1,260,17,"ms",0));
        addParam(intParam("tone","Tone",0,100,79,"%"));
        addParam(intParam("width","Width",0,100,72,"%"));
        addParam(intParam("echo","Echo",0,100,24,"%"));
        addParam(intParam("contrast","Contrast",0,100,15,"%"));
        addParam(choiceParam("ink","Ink",{"Erase","Dim","Mid","Bright"},3));
        auto local=[this](Param p){p.automatable=false; addParam(p);};
        local(floatParam("pen_x","Pen X",0,1,.5f));
        local(floatParam("pen_y","Pen Y",0,1,.5f));
        // Both edges are commands. Snapshot their states on load so a reload never paints.
        local(boolParam("undo","Undo",false));
        local(boolParam("mirror","Mirror",false));
        local(boolParam("invert","Invert",false));
        local(boolParam("import","Load",false));
        local(boolParam("clear","Clear",false));
        local(intParam("head","Cursor",0,64,0));
        now.plate=factory(0);
        for(int i=0;i<Plate::N;++i) {
            std::string n=std::to_string(i+1);
            local(intParam(("tile_"+n).c_str(),("Tile "+n).c_str(),0,255,now.plate.bits[i]));
        }
        // 0.2.0 sound: row waveform, breath noise, unsteady disc, row spacing, portamento, room, velocity, transport.
        addParam(choiceParam("wave","Wave",{"Sine","Triangle","Hollow","Reed","Glass","Drawn"}));
        addParam(intParam("air","Air",0,100,0,"%"));
        addParam(intParam("drift","Drift",0,100,0,"%"));
        addParam(logParam("stretch","Stretch",25,400,100,"%",0));
        addParam(intParam("glide","Glide",0,2000,0,"ms"));
        addParam(intParam("space","Space",0,100,0,"%"));
        addParam(intParam("touch","Touch",0,100,0,"%"));
        addParam(choiceParam("sync","Follow",{"Key","Song"}));
        addParam(intParam("lane_bend","Bend",0,24,12,"st"));
        // Drawing: tool, window on the plate, and two read-outs.
        local(choiceParam("tool","Tool",{"Pen","Line","Box","Ring","Spray"}));
        local(choiceParam("zoom","Zoom",{"1x","2x","4x"}));
        local(intParam("view_x","View X",0,48,0));
        local(intParam("view_y","View Y",0,16,0));
        local(intParam("spot","Spot",0,Plate::W*Plate::H,0));
        local(intParam("view_head","View Cursor",0,64,0));
        for(auto n:{"Redo","Copy","Paste","Up","Down","Left","Right","Flip","Glow","Seed","Next Photo"})
            local(boolParam((std::string("do_")+n).c_str(),n,false));
        local(choiceParam("lane","Lane",{"Level","Pitch","Tone","Air","Wave"}));
        local(floatParam("lane_x","Lane X",0,1,.5f));
        local(floatParam("lane_y","Lane Y",0,1,.5f));
        for(auto n:{"Flat","Ramp Up","Ramp Down","Hill","Scatter","Smooth"})
            local(boolParam((std::string("lane_")+n).c_str(),n,false));
        const char* laneNames[]={"Level","Pitch","Tone","Air","Wave"};
        for(int l=0;l<Lanes;++l) for(int i=0;i<LaneN;++i) {
            std::string n=std::to_string(i+1);
            local(intParam(("lane"+std::to_string(l)+"_"+n).c_str(),
                           (std::string(laneNames[l])+" Point "+n).c_str(),0,LaneTop,now.lanes[l][i]));
        }
        for(int i=0;i<ViewN;++i) {
            std::string n=std::to_string(i+1);
            local(intParam(("view_"+n).c_str(),("View "+n).c_str(),0,63,0));
        }
        // 0.3.1: which picture of the list is chosen, and its name. Appended last so older projects keep their meaning.
        local(intParam("pick","Picture",0,MaxPictures-1,0));
        local(boolParam("pick_name","Picture Name",false));
        // 0.4.0: the PHOTO page's list.
        local(intParam("shelf","List",0,(MaxPictures-1)/ListRows,0));
        for(int r=1;r<=ListRows;++r) local(boolParam(("row_"+std::to_string(r)).c_str(),("Photo Row "+std::to_string(r)).c_str(),false));
        for(int r=1;r<=ListRows;++r) local(boolParam(("row_name_"+std::to_string(r)).c_str(),("Row Name "+std::to_string(r)).c_str(),false));
        local(boolParam("shelf_prev","List Back",false));
        local(boolParam("shelf_next","List More",false));
        local(boolParam("shelf_refresh","Refresh",false));
        // 0.5.0: folders. Back leaves the open one, Drives goes to the top.
        local(boolParam("folder_up","Folder Up",false));
        local(boolParam("folder_drives","Drives",false));
        local(boolParam("folder_name","Folder Name",false));
        // 0.5.1: a picture of the Banks folder on a knob, for hosts without a touch screen (0 = none). Automatable, last.
        addParam(intParam("bank","Bank",0,gcbanks::kMost,0));
        programs();
        // Use the SDK resolver without a static string surviving DLL teardown.
        photos.start(mpc::detail::computePluginFolder());
    }
    bool photoBusy() const { return photos.busy(); }
    bool formatValue(int i,float v,std::string& out) override {
        if(i==Pick) { out=photos.count(); return true; }
        if(i==PickName) { out=photos.title(); return true; }
        if(i==FolderName) { out=photos.place(); return true; }
        if(i==Bank) { out=photos.bankText(int(std::floor(v+.5f))); return true; }
        if(i==Shelf) { out=std::to_string(std::min(int(v),lastShelf())+1)+"/"+std::to_string(lastShelf()+1); return true; }
        if(i>=RowName && i<RowName+ListRows) {
            const int at=shelf()*ListRows+i-RowName;
            out=photos.name(at);
            if(i==RowName && !photos.total()) out="No pictures here";
            return true;
        }
        if(i==ViewX || i==ViewY) {          // the first column or row in the window
            const int z=getInt(Zoom), most=i==ViewX?64-cols(z):24-rows(z);
            out=std::to_string(1+int(std::lround(v/(i==ViewX?48:16)*most))); return true;
        }
        if(i==Spot) {                       // where the pen is: column, and pitch above the key
            const int k=int(v)-1;
            if(k<0) { out="-"; return true; }
            const float st=12*std::log2(synth.ratios[getInt(Tuning)][k%24])*get(Stretch)*.01f;
            char b[40]; std::snprintf(b,sizeof b,"%d : +%.*f st",k/24+1,std::fabs(st-std::lround(st))<.05f?0:1,double(st));
            out=b; return true;
        }
        if((i>=PenX && i<Wave) || (i>=ViewHead && i<Bank)) {
            if(i==Lane) return false;
            out.clear(); return true;
        }
        return false;
    }
    void prepare(double sr,int) override { rate.store(float(sr)); reset(); }
    void reset() override { restart.store(true); }
    void parameterChanged(int i,float) override {
        if(i==PenX || i==PenY) pen.fetch_or(i==PenX?1u:2u);
        if(i==LaneX || i==LaneY) pen.fetch_or(i==LaneX?4u:8u);
    }
    void process(mpc::ProcessContext& c) override {
        if(restart.exchange(false)) {
            synth.reset(rate.load());
            for(int i=0;i<Plate::N;++i) now.plate.bits[i]=uint8_t(getInt(Tile+i));
            for(int l=0;l<Lanes;++l) for(int i=0;i<LaneN;++i) now.lanes[l][i]=uint8_t(getInt(LanePoint+l*LaneN+i));
            synth.lanes=now.lanes;
            for(int k=0;k<Keys;++k) keys[k]=getBool(keyParam(k));
            pen.store(0); ink=bar=Stroke{}; ink.idle=bar.idle=int(synth.fs);
            for(Queue* q:{&tiles,&points,&view}) *q=Queue{};
            refresh=pastN=futureN=0; touchedX=-1; quiet=int(2*synth.fs);
            seenZoom=getInt(Zoom); seenX=getInt(ViewX); seenY=getInt(ViewY); seenShelf=getInt(Shelf);
            photos.round.fetch_add(1);             // a picture asked for before the reload must not land on it
            look();
        }
        if(c.numOutputs<2) return;
        if(const int m=photos.setKnob.load(); m>=0) { tell(Bank,float(m)); photos.knob.store(m); photos.setKnob.store(-1); }
        else photos.knob.store(getInt(Bank));
        if(photos.renamed.exchange(false)) notifyHostParameterChanged(Bank);
        edit(c.numFrames);
        for(int i=0;i<Ink;++i) synth.s[i]=get(i);
        for(int i=Wave;i<=LaneBend;++i) synth.x[i-Wave]=get(i);
        const auto& t=c.transport;
        synth.controls(t.tempoValid && std::isfinite(t.bpm)?float(t.bpm):120.f);
        synth.follow(t.ppqPos,getInt(Sync)==1 && t.playing && t.ppqValid && std::isfinite(t.ppqPos));
        int e=0;
        for(int k=0;k<c.numFrames;++k) {
            while(e<c.numMidiEvents && c.midi[e].sampleOffset<=k) synth.event(c.midi[e++]);
            synth.sample(now.plate,c.outputs[0][k],c.outputs[1][k]);
        }
        report(c.numFrames);
    }
    // The project keeps the knob's file by its path: the number is only where that file is today.
    void saveExtraState(std::vector<uint8_t>& out) override { const auto f=photos.bankFile(); out.assign(f.begin(),f.end()); }
    void loadExtraState(const uint8_t* data,size_t size) override { photos.restoreBank(std::string(data,data+size)); }
private:
    void programs() {
        struct Sound { const char* name; int plate; float s[Ink]; float x[LaneBend-Wave+1]; int lanes; };
        // Volume Tuning Scan Beats Start Length Brush Photo | Attack Release Octave Blur Tone Width Echo Contrast
        // Wave Air Drift Stretch Glide Space Touch Follow Bend
        static const Sound all[]={
            {"Solar Thread",0,{80,0,0,4,1,64,0,1, 36,670,-1,17,79,72,24,15},{0,0,0,100,0,0,0,0,12},0},
            {"Blue Steps",1,{82,1,0,3,1,64,0,1, 6,260,0,5,96,52,33,31},{0,0,0,100,0,0,0,0,12},0},
            {"Twin Moons",2,{83,3,2,4,1,64,1,1, 110,1050,-1,64,97,88,40,8},{0,0,0,100,0,0,0,0,12},0},
            {"Wire Harp",3,{79,0,1,3,1,64,3,1, 4,480,-1,4,85,90,19,22},{0,0,0,100,0,0,0,0,12},0},
            {"Slow Glass",4,{85,4,2,5,1,64,0,1, 210,1200,0,92,93,66,30,10},{0,0,0,100,0,0,0,0,12},0},
            {"Paper Birds",5,{84,2,0,4,1,64,0,1, 6,320,-1,10,96,77,37,18},{0,0,0,100,0,0,0,0,12},0},
            {"Night Orbit",2,{84,9,2,6,1,64,0,1, 620,2600,-2,150,88,96,28,4},{0,24,55,100,0,62,20,0,12},1},
            {"Mastic Choir",4,{98,6,2,5,1,64,0,1, 260,1700,-1,70,60,84,12,8},{1,46,38,100,60,48,30,0,12},1},
            {"Reel Slip",0,{62,0,0,4,1,64,0,1, 20,800,-1,22,70,60,30,12},{0,8,62,100,90,30,0,0,5},2},
            {"Broken Lift",5,{92,5,5,2,1,64,0,1, 3,300,-1,4,72,70,34,20},{4,0,10,100,0,26,45,1,12},0},
            {"Organ Film",1,{94,7,0,3,1,64,0,1, 8,420,-1,14,58,40,14,10},{2,6,16,100,0,34,30,0,12},0},
            {"Hand Cut Bass",6,{98,0,0,2,1,64,0,1, 3,180,-2,6,46,20,0,25},{5,0,0,100,45,0,55,1,12},3},
            {"Wide Bells",3,{92,0,4,4,1,64,0,1, 2,1600,0,3,64,100,30,30},{0,0,12,134,0,55,50,0,12},4},
            {"Dust Weather",4,{70,1,5,3,1,64,0,1, 90,1400,-1,45,82,100,42,0},{0,100,70,170,0,58,10,0,12},5}};
        for(const auto& p:all) program(p.name,p.s,p.x,factory(p.plate),curves(p.lanes));
        for(const auto& p:scores()) {
            Plate plate; Curves lanes=neutral();
            p.paint(plate); p.lanes(lanes);
            program(p.name,p.s,p.x,plate,lanes);
        }
    }
    void program(const char* name,const float* s,const float* x,const Plate& plate,const Curves& lanes) {
        std::vector<float> v;
        for(int i=0;i<AllParams;++i)
            v.push_back(i<Ink?s[i]:i>=Tile && i<Wave?float(plate.bits[i-Tile])
                       :i>=Wave && i<=LaneBend?x[i-Wave]
                       :i>=LanePoint && i<ViewTile?float(lanes[(i-LanePoint)/LaneN][(i-LanePoint)%LaneN])
                       :param(i).def);
        addProgram(name,v);
    }
    static Curves curves(int kind) {
        Curves c=neutral();
        for(int i=0;i<LaneN;++i) {
            const float t=i/float(LaneN-1), turn=t*mpc::dsp::kTwoPi;
            auto put=[&](int l,float v){ c[l][i]=uint8_t(std::lround(std::clamp(v,0.f,1.f)*LaneTop)); };
            if(kind==1) { put(LaneLevel,.72f-.28f*std::cos(turn)); put(LaneTone,.6f-.4f*std::cos(turn)); put(LaneAir,.55f+.45f*std::cos(turn)); }
            if(kind==2) { put(LanePitch,t<.72f?.5f:.5f-.5f*(t-.72f)/.28f); put(LaneTone,t<.72f?1:1-1.6f*(t-.72f)); }
            if(kind==3) { put(LaneTone,1-.75f*std::fmod(t*4,1.f)); put(LaneLevel,1-.8f*std::fmod(t*4,1.f));
                          put(LaneWave,.5f+.36f*std::sin(turn)+.2f*std::sin(turn*2+.6f)+.1f*std::sin(turn*5)); }
            if(kind==4) { put(LaneLevel,1/(1+5*t)); put(LaneTone,1-.8f*t); }
            if(kind==5) { put(LaneAir,.6f+.4f*std::sin(turn*2)); put(LaneLevel,.65f+.35f*std::sin(turn*3+1)); }
        }
        return c;
    }
    // ---- the window on the plate -------------------------------------------------------------------------------
    static int cols(int z) { return 64>>z; }
    static int rows(int z) { return z==0?24:z==1?12:8; }
    int left(int z) const { return int(std::lround(getInt(ViewX)/48.f*(64-cols(z)))); }
    int foot(int z) const { return int(std::lround(getInt(ViewY)/16.f*(24-rows(z)))); }
    static void mark(Queue& q,int i) { if(!q.dirty[i]) { q.dirty[i]=true; ++q.n; } }
    // Zoomed cells are their own small parameters: 32 columns of 4 x 3 rows, or 16 columns of 4 x 2 rows.
    void look() {
        const int z=getInt(Zoom);
        if(z==0) return;
        const int x0=left(z), y0=foot(z), each=z==1?3:2, w=cols(z);
        for(int x=0;x<w;++x) for(int j=0;j<4;++j) {
            int v=0;
            for(int k=0;k<each;++k) v|=now.plate.at(x0+x,y0+j*each+k)<<(2*k);
            const int i=x*4+j;
            if(getInt(ViewTile+i)!=v) { set(ViewTile+i,float(v)); mark(view,i); }
        }
    }
    // ---- the list of pictures -----------------------------------------------------------------------------------
    int lastShelf() const { return std::max(0,(photos.total()-1)/ListRows); }
    int shelf() const { return std::min(getInt(Shelf),lastShelf()); }
    // A flip makes the screen read a row's name again.
    void relist() {
        for(int r=0;r<ListRows;++r) { set(RowName+r,getBool(RowName+r)?0.f:1.f); notifyHostParameterChanged(RowName+r); }
        set(FolderName,getBool(FolderName)?0.f:1.f); notifyHostParameterChanged(FolderName);
        notifyHostParameterChanged(Shelf);
    }
    void tell(int i,float v) { if(get(i)!=v) { set(i,v); notifyHostParameterChanged(i); } }
    // A zoom step opens round the place last drawn.
    void window() {
        const int z=getInt(Zoom);
        if(z!=seenZoom) {
            if(z>seenZoom && touchedX>=0) {
                const int mx=64-cols(z), my=24-rows(z);
                tell(ViewX,float(std::lround(std::clamp(touchedX-cols(z)/2,0,mx)*48.f/mx)));
                tell(ViewY,float(std::lround(std::clamp(touchedY-rows(z)/2,0,my)*16.f/my)));
            }
            seenZoom=z; seenX=seenY=-1;
        }
        if(getInt(ViewX)!=seenX || getInt(ViewY)!=seenY) { seenX=getInt(ViewX); seenY=getInt(ViewY); quiet=0; look(); }
    }
    // ---- editing ----------------------------------------------------------------------------------------------
    void remember() {
        past[pastEnd]=now; pastEnd=(pastEnd+1)%Depth; pastN=std::min(pastN+1,Depth); futureN=0;
    }
    uint32_t dice() { rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; return rng; }
    bool command(int p) {
        auto& a=now.plate;
        if(p>=RowKey && p<RowKey+ListRows) {
            const int at=shelf()*ListRows+p-RowKey;
            // The second tap of a double tap must not land on a row of the folder the first one opened.
            if(at<photos.total() && !photos.busy() && !opened) photos.ask(PhotoRow,at);
            return false;
        }
        if(p==ShelfPrev || p==ShelfNext) {
            tell(Shelf,float(std::clamp(shelf()+(p==ShelfNext?1:-1),0,lastShelf())));
            return false;
        }
        if(p==FolderUp || p==Drives) { photos.ask(p==Drives?PhotoDrives:PhotoUp,getInt(Pick)); return false; }
        if(p==Refresh) { photos.ask(PhotoList,getInt(Pick)); return false; }
        if(p==NextPhoto || p==Import) { photos.ask(p==Import?PhotoLoad:PhotoNext,getInt(Pick)); return false; }
        if(p==Undo) {
            if(!pastN) return false;
            future[futureN++]=now; pastEnd=(pastEnd+Depth-1)%Depth; --pastN; now=past[pastEnd]; return true;
        }
        if(p==Redo) {
            if(!futureN) return false;
            past[pastEnd]=now; pastEnd=(pastEnd+1)%Depth; pastN=std::min(pastN+1,Depth); now=future[--futureN]; return true;
        }
        const int z=getInt(Zoom), x0=left(z), y0=foot(z);
        if(p==Copy) {
            clip=Plate{}; clipW=cols(z); clipH=rows(z);
            for(int x=0;x<clipW;++x) for(int y=0;y<clipH;++y) clip.put(x,y,a.at(x0+x,y0+y));
            return false;
        }
        if(p==Paste && !clipW) return false;
        remember();
        if(p==Clear) a=Plate{};
        if(p==Invert) for(auto& b:a.bits) b=uint8_t(~b);
        if(p==Mirror) { const Plate old=a; for(int x=0;x<64;++x) for(int j=0;j<6;++j) a.bits[x*6+j]=old.bits[(63-x)*6+j]; }
        if(p==Paste) for(int x=0;x<clipW;++x) for(int y=0;y<clipH;++y) a.lift(x0+x,y0+y,clip.at(x,y));
        if(p==Up) a.shift(0,1);
        if(p==Down) a.shift(0,-1);
        if(p==Left) a.shift(-1,0);
        if(p==Right) a.shift(1,0);
        if(p==Flip) a.flip();
        if(p==Glow) a.glow();
        if(p==Seed) seed();
        if(p>=Flat && p<=Smooth) {
            const int l=getInt(Lane);
            auto& c=now.lanes[l];
            const auto old=c;
            const bool wave=l==LaneWave;
            for(int i=0;i<LaneN;++i) {
                const float t=i/float(LaneN-1);
                float v=float(c[i]);
                if(p==Flat) v=float(neutral()[l][i]);
                if(p==RampUp) v=t*LaneTop;
                if(p==RampDown) v=(1-t)*LaneTop;
                if(p==Hill) v=wave?(i<LaneN/2?LaneTop:0):LaneTop*std::sin(t*mpc::dsp::kPi);
                if(p==Scatter) v=float(dice()%(LaneTop+1));
                if(p==Smooth) {
                    const int m=wave?(i+LaneN-1)%LaneN:std::max(i-1,0), n=wave?(i+1)%LaneN:std::min(i+1,LaneN-1);
                    v=.25f*old[m]+.5f*old[i]+.25f*old[n];
                }
                c[i]=uint8_t(std::lround(v));
            }
        }
        return true;
    }
    // A fresh drawing: a held root, two wandering lines and a scatter of sparks.
    void seed() {
        auto& a=now.plate; a=Plate{};
        a.line(0,0,63,0,2,0);
        for(int k=0;k<2;++k) {
            int y=4+int(dice()%8)+6*k;
            for(int x=0;x<64;) {
                const int to=std::min(63,x+4+int(dice()%14)), next=std::clamp(y+int(dice()%9)-4,1,23);
                a.line(x,y,to,dice()%3?next:y,1+int(dice()%3),0);
                x=to+1+int(dice()%4); y=next;
            }
        }
        for(int k=0;k<14;++k) { const int x=int(dice()%64), y=8+int(dice()%16); a.lift(x,y,3); a.lift(x+1,y,1); }
    }
    // XYPad may deliver the axes in separate blocks. Give the other half 5 ms to arrive.
    bool arrived(Stroke& s,int bits,int n) {
        if(bits && !s.axis) s.wait=int(.005f*synth.fs);
        s.axis|=bits;
        if(!s.axis || (s.axis!=3 && (s.wait-=n)>0)) return false;
        s.axis=0; return true;
    }
    // The pad never says that a finger lifted, so a pause does. Shapes forgive a longer one unless the finger jumped.
    bool fresh(Stroke& s,float px,float py,bool slow) {
        const float jump=std::max(std::fabs(px-s.px),std::fabs(py-s.py));
        const bool begin=s.idle>=int(synth.fs*(slow && jump<.16f?.6f:.125f));
        s.px=px; s.py=py; s.idle=0;
        return begin;
    }
    void draw() {
        const int z=getInt(Zoom), tool=getInt(Tool), pot=getInt(Ink), size=getInt(Brush);
        const float px=get(PenX), py=get(PenY);
        const int x=left(z)+std::clamp(int(px*cols(z)),0,cols(z)-1), y=foot(z)+std::clamp(int(py*rows(z)),0,rows(z)-1);
        const bool shape=tool>0 && tool<4;
        if(fresh(ink,px,py,shape)) { remember(); base=now; ink.x0=ink.x=x; ink.y0=ink.y=y; }
        auto& a=now.plate;
        if(shape) {                         // redrawn from the first touch on every move, so the shape follows the finger
            a=base.plate;
            if(tool==1) a.line(ink.x0,ink.y0,x,y,pot,size);
            if(tool==2) a.box(ink.x0,ink.y0,x,y,pot);
            if(tool==3) a.ring(ink.x0,ink.y0,x,y,pot,size);
        } else if(tool==4) for(int k=0;k<3;++k) {
            const int r=z==0?3:2, dx=int(dice()%uint32_t(2*r+1))-r, dy=int(dice()%uint32_t(2*r+1))-r;
            a.put(x+dx,y+dy,pot?1+int(dice()%uint32_t(pot)):0);
        } else a.line(ink.x,ink.y,x,y,pot,size);
        ink.x=touchedX=x; ink.y=touchedY=y;
        tell(Spot,float(x*24+y+1));
    }
    void curve() {
        const float px=get(LaneX), py=get(LaneY);
        const int x=std::clamp(int(px*LaneN),0,LaneN-1), y=int(std::lround(std::clamp(py,0.f,1.f)*LaneTop));
        if(fresh(bar,px,py,false)) { remember(); bar.x=x; bar.y=y; }
        const int n=std::max(1,std::abs(x-bar.x));
        for(int i=0;i<=n;++i)
            now.lanes[getInt(Lane)][(bar.x*(n-i)+x*i+n/2)/n]=uint8_t((bar.y*(n-i)+y*i+n/2)/n);
        bar.x=x; bar.y=y;
    }
    void edit(int n) {
        bool changed=false;
        const int most=int(synth.fs);
        ink.idle=std::min(ink.idle+n,most); bar.idle=std::min(bar.idle+n,most);
        opened=std::max(0,opened-n);
        window();
        for(int k=0;k<Keys;++k) {
            const int p=keyParam(k);
            const bool on=getBool(p);
            if(on==keys[k]) continue;
            keys[k]=on;
            ink.idle=bar.idle=most;
            changed|=command(p);
        }
        if(getInt(Shelf)!=seenShelf) { seenShelf=getInt(Shelf); relist(); }
        if(photos.ready.load()) {              // the worker's answer: the name to show, and the picture if asked for
            // Loading alone must not alter the saved state; a tap flips Picture Name so the screen reads it again.
            const bool current=photos.answers==photos.round.load();
            if(photos.asked && current) { tell(Pick,float(photos.pick)); set(PickName,getBool(PickName)?0.f:1.f); }
            if(photos.asked && current) {
                if(photos.show>=0) { tell(Shelf,float(photos.show/ListRows)); seenShelf=getInt(Shelf); opened=int(synth.fs*.35f); }
                relist();
            }
            if(photos.banked && current) { set(PickName,getBool(PickName)?0.f:1.f); relist(); }
            notifyHostParameterChanged(PickName);
            notifyHostParameterChanged(FolderName);
            notifyHostParameterChanged(Pick);
            if(photos.loaded && current) { remember(); now.plate=photos.plate; ink.idle=bar.idle=most; changed=true; }
            photos.ready.store(false);
        }
        const int bits=int(pen.exchange(0));
        if(arrived(ink,bits&3,n)) { draw(); changed=true; }
        if(arrived(bar,bits>>2,n)) { curve(); changed=true; }
        if(!changed) return;
        quiet=0;
        // Commit all edited values immediately so a save does not depend on the screen catching up.
        for(int j=0;j<Plate::N;++j) if(getInt(Tile+j)!=now.plate.bits[j]) { set(Tile+j,float(now.plate.bits[j])); mark(tiles,j); }
        bool waveMoved=false;
        for(int l=0;l<Lanes;++l) for(int i=0;i<LaneN;++i) {
            const int j=l*LaneN+i;
            if(getInt(LanePoint+j)==now.lanes[l][i]) continue;
            set(LanePoint+j,float(now.lanes[l][i])); mark(points,j);
            waveMoved|=l==LaneWave;
        }
        synth.lanes=now.lanes;
        if(waveMoved) {
            if(getInt(Wave)!=5) tell(Wave,5);               // drawing the waveform puts it to work
            synth.shape(5);
        }
        look();
    }
    void send(Queue& q,int first,int size,int& budget) {
        for(int i=0;i<size && q.n && budget;++i) {
            const int j=q.at; q.at=(q.at+1)%size;
            if(q.dirty[j]) { notifyHostParameterChanged(first+j); q.dirty[j]=false; --q.n; --budget; }
        }
    }
    // Bounded screen report following the family's Sporez pattern. No worker thread.
    void report(int n) {
        quiet=std::max(0,quiet-n);
        if((refresh-=n)>0) return;
        refresh=int(synth.fs*.017f);
        if(quiet) return;
        int budget=8;
        const int z=getInt(Zoom);
        int inside=synth.head;
        if(z && synth.headAt>=0) {
            const float at=(synth.headAt-left(z))/cols(z);
            inside=at>=0 && at<1?1+int(at*64):0;
        }
        for(auto [p,v]:{std::pair<int,int>{Head,synth.head},{ViewHead,inside}})
            if(getInt(p)!=v) { set(p,float(v)); notifyHostParameterChanged(p); --budget; }
        send(view,ViewTile,ViewN,budget);
        send(points,LanePoint,Lanes*LaneN,budget);
        send(tiles,Tile,Plate::N,budget);
    }
};

GC_PLUGIN_ENTRY(PaintedScore)
