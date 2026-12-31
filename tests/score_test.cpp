#define GC_PLUGIN_ENTRY(Class)
#include "PaintedScore.cpp"
#include <cstdlib>
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAILED line %d %s\n",__LINE__,#x); std::exit(1); } } while(false)
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>

int main() {
    auto plugin=std::make_unique<PaintedScore>();
    auto& p=*plugin;
    float l[512],r[512]; float* out[]={l,r};
    mpc::ProcessContext c;
    c.outputs=out; c.numOutputs=2; c.numFrames=128;
    auto tick=[&](int n=128) { c.numFrames=n; p.process(c); };
    auto paint=[&](int x,int y) { p.set(PenX,(x+.5f)/64); p.set(PenY,(y+.5f)/24); tick(); };
    auto press=[&](int k) { p.set(k,p.getBool(k)?0:1); tick(); };
    auto settle=[&]() {                        // the picture worker answers on its own time
        for(int i=0;i<600;++i) { tick(); if(!p.photoBusy()) return; std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
        CHECK(!"picture worker did not answer");
    };
    auto choose=[&](int n) { settle(); for(int i=0;i<12 && p.getInt(Pick)!=n;++i) { press(NextPhoto); settle(); } CHECK(p.getInt(Pick)==n); };
    auto plate=[&](){ Plate a; for(int i=0;i<Plate::N;++i) a.bits[i]=uint8_t(p.getInt(Tile+i)); return a; };
    p.prepare(48000,512); tick();
    CHECK(plate().bits==factory(0).bits);
    for(int q=0;q<6;++q) {p.setProgram(q); p.reset(); tick(); CHECK(plate().bits==factory(q).bits);}
    // Every program: unique short name, legal values, ink on the plate, and the saved lanes are the ones that play.
    CHECK(p.numPrograms()==14+int(scores().size()) && p.numPrograms()==64);
    for(size_t q=0;q<scores().size();++q) {
        const auto& w=scores()[q];
        CHECK(std::string(w.name).size()<=20);
        for(size_t k=0;k<q;++k) CHECK(std::string(scores()[k].name)!=w.name);
        for(int i=0;i<Ink;++i) CHECK(w.s[i]>=p.param(i).min && w.s[i]<=p.param(i).max);
        for(int i=Wave;i<=LaneBend;++i) CHECK(w.x[i-Wave]>=p.param(i).min && w.x[i-Wave]<=p.param(i).max);
        Plate a; Curves c=neutral(); w.paint(a); w.lanes(c);
        CHECK(a.bits!=Plate{}.bits);
        p.setProgram(14+int(q)); p.reset(); tick(); CHECK(plate().bits==a.bits);
        for(int i=0;i<Ink;++i) CHECK(std::fabs(p.get(i)-w.s[i])<=.002f*std::fabs(w.s[i])+1e-4f);
        for(int l=0;l<Lanes;++l) for(int i=0;i<LaneN;++i) CHECK(p.getInt(LanePoint+l*LaneN+i)==c[l][i]);
    }
    p.setProgram(5); p.reset(); tick();
    press(Clear); CHECK(plate().bits==Plate{}.bits);
    paint(0,0); paint(63,23);
    auto stroke=plate();
    CHECK(stroke.at(63,23)==3 && stroke.at(0,0)==3);
    for(int x=0;x<64;++x) CHECK(stroke.at(x,(x*23+31)/63)==3);
    press(Undo); CHECK(plate().bits==Plate{}.bits);
    press(Undo); /* back past the Clear */ CHECK(plate().bits==factory(5).bits);
    press(Redo); CHECK(plate().bits==Plate{}.bits); press(Redo); CHECK(plate().bits==stroke.bits);
    press(Mirror); CHECK(plate().at(63,0)==3);
    press(Invert); CHECK(plate().at(63,0)==0 && plate().at(0,0)==3);
    for(int file=1;file<=3;++file) {
        choose(file-1); press(Import); settle();
        auto a=plate();
        CHECK(a.at(0,23)==3 && a.at(63,0)==2 && a.at(20,5)==1 && a.at(63,23)==0);
        press(Clear);
    }
    choose(0); press(Import); settle(); auto saved=plate();
    auto chunk=p.internalSaveState();
    for(int file=4;file<=5;++file) { choose(file-1); press(Import); settle(); CHECK(plate().bits==saved.bits); }
    // A new instance with no original files must still sound from its saved plate.
#ifdef _WIN32
    _putenv_s("MPC_PLUGIN_FOLDER","build/empty");
#else
    setenv("MPC_PLUGIN_FOLDER","build/empty",1);
#endif
    auto clean=std::make_unique<PaintedScore>();
    CHECK(clean->internalLoadState(chunk.data(),chunk.size()));
    clean->reset(); clean->process(c);
    for(int i=0;i<Plate::N;++i) CHECK(clean->getInt(Tile+i)==saved.bits[i]);
    {   // The PHOTO page walks through any folder: drives, folders inside folders, and back again.
        auto calm=[&]{ settle(); for(int i=0;i<200;++i) tick(); };         // past the double-tap guard
        auto row=[&](int r){ std::string s; p.formatValue(RowName+r,0,s); return s; };
        auto place=[&]{ std::string s; p.formatValue(FolderName,0,s); return s; };
        auto open=[&](const std::string& name) {
            while(p.getInt(Shelf)) press(ShelfPrev);
            for(int page=0;page<40;++page) {
                for(int r=0;r<ListRows;++r) if(row(r)==name) { press(RowKey+r); calm(); return; }
                press(ShelfNext);
            }
            std::fprintf(stderr,"no row %s in %s\n",name.c_str(),place().c_str()); for(int r=0;r<ListRows;++r) std::fprintf(stderr,"  %s\n",row(r).c_str()); CHECK(false);
        };
        press(Drives); calm(); press(Clear); CHECK(place()=="All drives");
        open("Documents >"); CHECK(place()=="Documents" && row(0)=="Empty >" && row(1)=="Many >" && row(2)=="Trips >" && row(3).empty());
        press(RowKey+7); calm(); CHECK(place()=="Documents");               // an empty row does nothing
        open("Empty >"); CHECK(row(0)=="No pictures here"); press(RowKey); calm(); press(FolderUp); calm();
        open("Trips >"); CHECK(row(0)=="Deep >" && row(1).empty());         // other files are not listed
        open("Deep >"); open("Deeper >"); CHECK(place()=="Documents/Trips/Deep/Deeper");
        CHECK(plate().bits==Plate{}.bits);
        open("found.png"); CHECK(plate().bits==saved.bits && row(0)=="* found.png");
        press(FolderUp); calm(); CHECK(place()=="Documents/Trips/Deep");
        press(FolderUp); calm(); press(FolderUp); calm(); CHECK(place()=="Documents");
        open("Many >"); CHECK(p.getInt(Shelf)==0);
        open("f20 >"); CHECK(p.getInt(Shelf)==0 && row(0)=="last.png");
        press(FolderUp); calm(); CHECK(p.getInt(Shelf)==2 && row(4)=="f20 >"); // the folder just left is on the screen
        press(ShelfNext); press(ShelfNext); press(ShelfNext); CHECK(p.getInt(Shelf)==3);
        for(int i=0;i<6;++i) press(ShelfPrev);
        CHECK(p.getInt(Shelf)==0);
        press(FolderUp); calm(); press(RowKey+1); settle(); press(RowKey); calm(); // a double tap opens one folder only
        CHECK(place()=="Documents/Many");
        press(FolderUp); calm(); press(FolderUp); calm(); CHECK(place()=="All drives");
        press(FolderUp); calm(); CHECK(place()=="All drives");              // nothing above the drives
        press(Clear); open("Score Studio >"); open("2.jpg"); CHECK(plate().at(0,23)==3);
        press(Clear); open("4.png"); CHECK(plate().bits==Plate{}.bits);     // a broken file changes nothing
        press(Refresh); calm(); CHECK(place()=="Score Studio" && row(3)=="* 4.png");
    }
    std::puts("PASS drawings, edits, programs, JPG PNG BMP, invalid/oversize/missing files, file-free recovery");
    // ---- drawing tools, zoom window, history, lanes -------------------------------------------------------------
    auto rest=[&](){ for(int i=0;i<500;++i) tick(); };
    auto rows=[](int z){ return z==0?24:z==1?12:8; };
    auto touch=[&](int col,int row) {           // a cell of the window that is open now
        int z=p.getInt(Zoom); p.set(PenX,(col+.5f)/(64>>z)); p.set(PenY,(row+.5f)/rows(z)); tick(); };
    auto window=[&](int x0,int y0) {            // what the zoomed picture parameters say
        int z=p.getInt(Zoom), each=z==1?3:2; auto a=plate();
        for(int x=0;x<(64>>z);++x) for(int y=0;y<rows(z);++y)
            CHECK(((p.getInt(ViewTile+x*4+y/each)>>(2*(y%each)))&3)==a.at(x0+x,y0+y));
    };
    p.setProgram(0); p.reset(); tick(); rest(); press(Clear);
    p.set(Tool,1); touch(10,5); touch(30,9); touch(20,5); rest();
    { auto a=plate(); int n=0; for(int x=0;x<64;++x) for(int y=0;y<24;++y) n+=a.at(x,y)>0;
      CHECK(n==11 && a.at(10,5)==3 && a.at(20,5)==3); }     // only the last position of a shape stays
    press(Undo); CHECK(plate().bits==Plate{}.bits); rest();
    p.set(Tool,2); p.set(Ink,1); touch(4,2); touch(7,6); rest();
    { auto a=plate(); for(int x=4;x<8;++x) for(int y=2;y<7;++y) CHECK(a.at(x,y)==1); CHECK(a.at(8,2)==0 && a.at(3,2)==0); }
    press(Clear); p.set(Tool,3); p.set(Ink,3); touch(10,4); touch(30,20); rest();
    { auto a=plate(); CHECK(a.at(20,4)==3 && a.at(20,20)==3 && a.at(10,12)==3 && a.at(30,12)==3 && a.at(20,12)==0); }
    press(Clear); p.set(Tool,0); touch(40,15); rest();
    p.set(Zoom,2); tick();                                  // opens round the last mark
    CHECK(p.getInt(ViewX)==32 && p.getInt(ViewY)==11); window(32,11);
    touch(0,0); rest(); CHECK(plate().at(32,11)==3); window(32,11);
    p.set(ViewX,48); p.set(ViewY,16); tick(); window(48,16); touch(15,7); rest(); CHECK(plate().at(63,23)==3);
    p.set(Zoom,1); tick(); window(p.getInt(ViewX)*32/48,int(std::lround(p.getInt(ViewY)*12/16.f)));
    p.set(ViewX,0); p.set(ViewY,0); tick(); window(0,0);
    touch(31,11); rest(); CHECK(plate().at(31,11)==3); window(0,0);
    press(Copy); p.set(ViewX,48); tick(); press(Paste); CHECK(plate().at(63,11)==3 && plate().at(40,15)==3);
    auto before=plate();
    press(Up); CHECK(plate().at(63,12)==3); press(Down); press(Right); CHECK(plate().at(0,11)==3); press(Left);
    CHECK(plate().at(31,11)==3);
    for(int i=0;i<4;++i) press(Undo);
    CHECK(plate().bits==before.bits);
    press(Glow); CHECK(plate().at(31,12)==2 && plate().at(31,11)==3); press(Seed);
    { auto a=plate(); int n=0; for(int x=0;x<64;++x) for(int y=0;y<24;++y) n+=a.at(x,y)>0; CHECK(n>120 && n<500); }
    for(int i=0;i<40;++i) press(Glow);
    for(int i=0;i<60;++i) press(Undo);
    for(int i=0;i<60;++i) press(Redo);                      // the history is bounded and survives both ends
    p.set(Lane,LanePitch); p.set(LaneX,.02f); p.set(LaneY,1); tick(); p.set(LaneX,.98f); p.set(LaneY,0); tick(); rest();
    CHECK(p.getInt(LanePoint+LaneN)==LaneTop && p.getInt(LanePoint+2*LaneN-1)==0);
    CHECK(std::abs(p.getInt(LanePoint+LaneN+16)-LaneTop/2)<=1);
    press(Flat); for(int i=0;i<LaneN;++i) CHECK(p.getInt(LanePoint+LaneN+i)==LaneTop/2);
    p.set(Lane,LaneWave); press(RampUp); CHECK(p.getInt(Wave)==5);
    auto full2=p.internalSaveState();
    auto other=std::make_unique<PaintedScore>();
    CHECK(other->internalLoadState(full2.data(),full2.size())); other->process(c);
    for(int i=0;i<Count;++i) if(i!=Head && i!=ViewHead) CHECK(other->get(i)==p.get(i));
    std::puts("PASS shapes, zoom windows, copy, nudge, glow, seed, 24-step history, lanes, state");
    p.setProgram(0); p.reset(); tick(); rest();
    p.set(Octave,0); p.set(Attack,2); p.set(Blur,1); p.set(Echo,0);
    p.set(Width,0); p.set(Tone,100); p.set(Contrast,0); p.set(Direction,3);
    auto signal=[&](int row,int ink,int note,int tuning,int sr) {   // Glass and Drawn cross zero more than once a turn
        p.prepare(sr,512); tick(); press(Clear);
        p.set(Tuning,float(tuning)); p.set(Ink,float(ink)); paint(0,row);
        auto ev=mpc::MidiEvent::noteOn(0,note,100,13); c.numMidiEvents=1; c.midi=&ev;
        tick(); c.numMidiEvents=0;
        for(int k=0;k<13;++k) CHECK(l[k]==0);
        double power=0; int count=0; float prev=0;
        for(int i=0;i<sr+4096;) {
            int n=std::min(1+(i*19+31)%512,sr+4096-i);
            tick(n);
            for(int j=0;j<n;++j,++i) {
                CHECK(std::isfinite(l[j]) && std::fabs(l[j])<1);
                if(i>=4096) {power+=l[j]*l[j]; count+=(l[j]>0 && prev<=0);}
                prev=l[j];
            }
        }
        int expected=int(std::round(mpc::dsp::midiToHz(float(note))*Engine().ratios[tuning][row]));
        if(expected>=.48*sr) CHECK(power==0);
        else if(p.getInt(Wave)<4 && p.get(Stretch)==100) CHECK(std::abs(count-expected)<=1);
        else if(p.getInt(Wave)<4) CHECK(std::abs(count-1760)<=1);
        std::printf("row %d tuning %d -> %d crossings/s, RMS %.4f\n",row,tuning,count,std::sqrt(power/sr));
        return power;
    };
    auto full=signal(0,3,69,0,48000);
    auto dim=signal(0,1,69,0,48000);
    CHECK(full>dim*7 && full<dim*10);
    signal(1,3,69,0,44100); signal(12,3,69,1,48000);
    signal(5,3,69,2,48000); signal(12,3,69,3,96000); signal(12,3,69,4,48000);
    signal(23,3,120,0,44100);
    // Waveforms: same pitch, similar level, nothing above the harmonics that fit.
    for(int w=0;w<6;++w) { p.set(Wave,float(w)); auto v=signal(0,3,69,0,48000); CHECK(v>full*.5f && v<full*1.6f); }
    p.set(Wave,3); signal(0,3,120,0,44100); p.set(Wave,0);
    p.set(Stretch,200); signal(12,3,69,1,48000); p.set(Stretch,100);
    p.set(Air,100); { double v=0; p.prepare(48000,512); tick(); auto on=mpc::MidiEvent::noteOn(0,69,100,0);
        c.numMidiEvents=1; c.midi=&on; tick(); c.numMidiEvents=0;
        for(int i=0;i<800;++i) { tick(); for(int k=0;k<128;++k) v+=l[k]*l[k]; }
        v/=800*128/48000.; std::printf("air RMS %.4f\n",std::sqrt(v/48000)); CHECK(v>full*.3f && v<full*3); }
    p.set(Air,0);
    auto eng=std::make_unique<Engine>();
    for(int mode=0;mode<5;++mode) {
        eng->reset(48000);
        for(int j=0;j<Ink;++j) eng->s[j]=p.get(j);
        for(int j=Wave;j<=LaneBend;++j) eng->x[j-Wave]=p.get(j);
        eng->s[Direction]=float(mode); eng->s[Beats]=1;
        eng->controls(120);
        eng->event(mpc::MidiEvent::noteOn(0,60,100));
        auto a=factory(0);
        for(int k=0;k<36001;++k) {
            eng->sample(a,l[0],r[0]);
            if(k==0) CHECK(eng->head==(mode==1?64:1));
            if(k==12032) CHECK(eng->head==(mode==3?1:32));
            if(k==24032 && mode==4) CHECK(eng->voices[3].released);
            if(k==24032 && mode==2) CHECK(eng->head==63);
            if(k==24032 && mode==0) CHECK(eng->head==1);
        }
    }
    std::printf("PASS pitch, dynamics, Nyquist, five scan modes at 120 bpm, offset MIDI. Voice %zu bytes\n",sizeof(Engine::Voice));
    {   // Song: every voice sits where the song is. Random stays inside the region. The room dies away.
        eng->reset(48000); eng->s[Direction]=0; eng->s[Beats]=3; eng->controls(120); eng->follow(18,true);
        eng->event(mpc::MidiEvent::noteOn(0,60,100)); auto a=factory(0); eng->sample(a,l[0],r[0]);
        CHECK(eng->head==32);
        eng->follow(-1,true); eng->gap=0; eng->sample(a,l[0],r[0]); CHECK(eng->head==48);
        eng->follow(0,false); eng->s[Direction]=5; eng->s[Start]=60; eng->s[Span]=8; eng->s[Beats]=0; eng->controls(120);
        int seen=0; for(int k=0;k<96000;++k) { eng->sample(a,l[0],r[0]); if(k>40 && eng->head) { CHECK(eng->head>=60 || eng->head<=3); seen|=1<<(eng->head%8); } }
        CHECK(seen==255);
        eng->x[Space-Wave]=100; for(int k=0;k<48000;++k) eng->sample(a,l[0],r[0]);
        eng->event(mpc::MidiEvent::noteOff(0,60)); double early=0,late=0;
        for(int k=0;k<480000;++k) { eng->sample(a,l[0],r[0]); CHECK(std::isfinite(l[0]) && std::fabs(l[0])<1);
            if(k>48000 && k<72000) early+=l[0]*l[0]; if(k>456000) late+=l[0]*l[0]; }
        CHECK(early>1e-6 && late<early*1e-6);
    }
    {   // The Banks folder in the plugin's own folder, on the Bank knob: no touch screen needed.
        namespace fs=std::filesystem;
        const fs::path plug="build/banktest", banks=plug/"Content/Banks";
        fs::remove_all(plug); fs::create_directories(banks/"More"); fs::create_directories(plug/"Banks");
        const fs::path pic="build/fixtures/Content/1.png";
        fs::copy_file(pic,banks/"Alpha.png"); std::ofstream(banks/"Bad.png")<<"broken"; std::ofstream(banks/"notes.txt")<<"no";
        fs::copy_file(pic,banks/"More/Beta.png"); fs::copy_file(pic,plug/"Banks/Own.png");
#ifdef _WIN32
        _putenv_s("MPC_PLUGIN_FOLDER","build/banktest");
#else
        setenv("MPC_PLUGIN_FOLDER","build/banktest",1);
#endif
        std::unique_ptr<PaintedScore> q;
        auto run=[&]{ for(int i=0;i<100;++i) { c.numFrames=128; q->process(c); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } };
        auto text=[&](int i){ std::string s; q->formatValue(i,q->get(i),s); return s; };
        auto ink=[&]{ Plate a; for(int i=0;i<Plate::N;++i) a.bits[i]=uint8_t(q->getInt(Tile+i)); return a; };
        auto turn=[&](int n){ q->set(Bank,float(n)); run(); };
        auto wipe=[&]{ q->set(Clear,q->getBool(Clear)?0:1); run(); };
        auto fresh=[&]{ q=std::make_unique<PaintedScore>(); q->prepare(48000,512); run(); };
        fresh();
        CHECK(text(Bank)=="None");
        wipe(); turn(1); CHECK(text(Bank)=="Alpha" && text(PickName)=="Alpha.png" && ink().bits==saved.bits);
        wipe(); turn(3); CHECK(text(Bank)=="Beta" && ink().bits==saved.bits);        // a folder inside
        wipe(); turn(4); CHECK(text(Bank)=="Own" && ink().bits==saved.bits);         // <plugin>/Banks
        wipe(); turn(2); CHECK(ink().bits==Plate{}.bits && text(PickName)=="Bad.png (cannot read)");
        turn(70); CHECK(text(Bank)=="--" && ink().bits==Plate{}.bits);
        turn(4); q->setProgram(3); q->reset(); run(); CHECK(q->getInt(Bank)==4 && ink().bits==factory(3).bits);
        turn(0); turn(4);
        const auto kept=q->internalSaveState();
        fs::remove(banks/"Bad.png");                                                 // the files after it move down one
        fresh(); CHECK(q->internalLoadState(kept.data(),kept.size())); q->reset(); run();
        CHECK(text(Bank)=="Own" && q->getInt(Bank)==3 && ink().bits==saved.bits);
        // A picture from elsewhere puts the knob at None.
        auto tap=[&](int k){ q->set(k,q->getBool(k)?0:1); run(); };
        wipe(); fs::copy_file(pic,plug/"Content/Other.png"); tap(Import); CHECK(text(PickName)=="Other.png" && ink().bits==saved.bits && q->getInt(Bank)==0);
        fs::remove_all(plug);
        std::puts("PASS Banks folder on the Bank knob");
    }
    std::puts("PASS waveforms, stretch, air, song position, random scan, room decay");
}
