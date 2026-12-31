// Painted Score • the pictures it can paint from. SPDX-License-Identifier: MIT
// A worker thread reads one folder at a time and decodes the chosen picture, so nothing is read on the audio thread.
// It starts at the drives and can walk into any folder on any of them; folders come first, then the pictures.
// No stat(): its arm32 ABI broke an earlier plugin.
#pragma once
#include "Plate.h"
#include "gc_banks.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#if !defined(_WIN32)
#include <dirent.h>
#else
#include "win_files.h"
#endif

namespace ps {
#if defined(_WIN32)
using namespace winfs;
#endif
constexpr int MaxPictures=2000;                  // rows shown for one folder
enum { PhotoScan=1, PhotoNext=2, PhotoLoad=4, PhotoRow=8, PhotoList=16, PhotoUp=32, PhotoDrives=64 };

class Photos {
public:
    // Worker -> audio. Read `pick` and `plate` only while ready is true, then clear it.
    std::atomic<bool> ready{false};
    int pick=0;
    unsigned answers=0;                  // the round of taps this answers: a reload starts a new one
    std::atomic<unsigned> round{0};
    bool loaded=false, asked=false;       // asked: a key was tapped (not the first look on loading)
    bool banked=false;                    // the Bank knob painted it
    // The Bank knob. Audio -> worker: where the hand has it. Worker -> audio: where to move it (-1: nowhere).
    std::atomic<int> knob{0}, setKnob{-1};
    std::atomic<bool> renamed{false};     // the files changed: the knob's text must be read again
    int show=-1;                         // a folder was opened or left: the row to bring into view
    Plate plate;

    ~Photos() {
        { std::lock_guard<std::mutex> l(lock_); quit_=true; }
        wake_.notify_all();
        if(worker_.joinable()) worker_.join();
    }
    void start(const std::string& pluginFolder) {
        folder_=pluginFolder;
        want_.store(PhotoScan);
        busy_.store(true);
        worker_=std::thread([this]{ work(); });
    }
    // Audio thread: no lock, the worker looks again within 30 ms.
    void ask(int what,int current) { current_.store(current); askedIn_.store(round.load()); busy_.store(true); want_.fetch_or(what); }
    bool busy() const { return busy_.load() || ready.load(); }
    // UI thread: the knob's text, the file it shows (for the project), and that file coming back with a project.
    std::string bankText(int place) const { return shelf_.text(place); }
    std::string bankFile() { std::lock_guard<std::mutex> l(lock_); return bankFile_; }
    void restoreBank(const std::string& file) { std::lock_guard<std::mutex> l(lock_); bankFile_=file; restored_.store(true); }
    // UI thread.
    std::string title() { std::lock_guard<std::mutex> l(lock_); return title_; }
    std::string count() { std::lock_guard<std::mutex> l(lock_); return count_; }
    std::string place() { std::lock_guard<std::mutex> l(lock_); return place_; }
    // How many folders and pictures the open folder has, and the name of one of them ("" past the end).
    int total() const { return total_.load(); }
    std::string name(int at) {
        std::lock_guard<std::mutex> l(lock_);
        return at>=0 && at<int(names_.size())?names_[size_t(at)]:std::string();
    }

private:
    struct Entry { std::string name, path; bool folder; };
    std::string bad_;                    // worker only: a knob's file that could not be read
    std::string folder_, dir_, chosen_;  // the plugin's folder, the open one ("" = the drives), the picture last chosen
    std::vector<Entry> files_;           // worker only
    std::string title_, count_="-", place_="Reading the drives";
    std::vector<std::string> names_;
    std::atomic<int> total_{0};
    gcbanks::Shelf shelf_{picture};
    gcbanks::Knob bankKnob_;
    std::string bankFile_;               // under lock_: the Banks file the knob shows ("" = none)
    std::atomic<bool> restored_{false};
    std::thread worker_;
    std::mutex lock_;
    std::condition_variable wake_;
    std::atomic<int> want_{0}, current_{0};
    std::atomic<unsigned> askedIn_{0};
    std::atomic<bool> busy_{false};
    bool quit_=false;

    static std::string lower(std::string s) { for(auto& c:s) if(c>='A' && c<='Z') c=char(c-'A'+'a'); return s; }
    static bool picture(const std::string& name) {
        const auto n=lower(name);
        for(const char* e:{".png",".jpg",".jpeg",".bmp"}) {
            const std::string x=e;
            if(n.size()>x.size() && n.compare(n.size()-x.size(),x.size(),x)==0) return true;
        }
        return false;
    }
    static bool opens(const std::string& path) {
        DIR* d=opendir(path.c_str());
        if(d) closedir(d);
        return d!=nullptr;
    }
    static bool before(const Entry& a,const Entry& b) {
        if(a.folder!=b.folder) return a.folder;
        const auto x=lower(a.name), y=lower(b.name);
        return x!=y?x<y:a.name<b.name;
    }
    // The folders and pictures in one folder. False when it is gone.
    static bool read(const std::string& dir,std::vector<Entry>& out) {
        out.clear();
        DIR* d=opendir(dir.c_str());
        if(!d) return false;
        while(dirent* e=readdir(d)) {
            const std::string n=e->d_name, path=dir+"/"+n;
            if(n.empty() || n[0]=='.') continue;                  // hidden files, macOS "._" shadows
            if(e->d_type==DT_DIR) out.push_back({n,path,true});
            else if(picture(n)) out.push_back({n,path,false});
            // Links, and drive formats that do not say what an entry is: it is a folder if it opens as one.
            else if((e->d_type==DT_UNKNOWN || e->d_type==DT_LNK) && opens(path)) out.push_back({n,path,true});
            if(out.size()>=20000) break;
        }
        closedir(d);
        std::sort(out.begin(),out.end(),before);
        if(out.size()>size_t(MaxPictures)) out.resize(size_t(MaxPictures));
        return true;
    }
    // Every drive, and the plugin's own Content folder once Score Studio has saved something there.
    std::vector<Entry> drives() const {
        std::vector<Entry> out;
        auto add=[&](const std::string& name,const std::string& path) {
            for(const auto& o:out) if(o.path==path) return;
            if(!name.empty() && opens(path)) out.push_back({name,path,true});
        };
#if defined(_WIN32)
        for(const auto& p:winfs::allPlaces()) add(p.first,p.second);
#else
        const std::string own=up(up(folder_));                    // <drive>/VST2 Plugins/<plugin folder>
        add(leaf(own),own);
#if defined(SCORE_DRIVE_ROOT)                                    // tools/check_linux.sh: a folder that stands in for /media
        for(const std::string root:{SCORE_DRIVE_ROOT})
#else
        for(const std::string root:{"/media","/mnt"})
#endif
            if(DIR* d=opendir(root.c_str())) {
                std::vector<std::string> names;
                while(dirent* e=readdir(d)) { const std::string n=e->d_name; if(!n.empty() && n[0]!='.') names.push_back(n); }
                closedir(d);
                std::sort(names.begin(),names.end());
                for(const auto& n:names) add(n,root+"/"+n);
            }
#endif
        add("Banks",folder_+"/Content/Banks");
        std::vector<Entry> inside;
        if(read(content(),inside) && std::any_of(inside.begin(),inside.end(),[](const Entry& e){ return !e.folder; }))
            out.push_back({"Score Studio",content(),true});
        return out;
    }
    std::string content() const { return folder_+"/Content"; }
    static std::string up(const std::string& p) { const size_t k=p.find_last_of('/'); return k==std::string::npos?std::string():p.substr(0,k); }
    static std::string leaf(const std::string& p) { return p.substr(p.find_last_of('/')+1); }
    // Where Back leads: the folder round this one, or the drives from the top of a drive.
    std::string outside() const {
        for(const auto& d:drives()) if(d.path==dir_) return {};
        return up(dir_);
    }
    // Read the open folder again. When it is gone (a stick pulled out) the nearest one that is left opens.
    void scan() {
        while(!dir_.empty() && !read(dir_,files_)) dir_=outside();
        if(dir_.empty()) files_=drives();
    }
    int find(const std::string& path) const {
        for(size_t i=0;i<files_.size();++i) if(files_[i].path==path) return int(i);
        return -1;
    }
    static std::string fit(const std::string& n,size_t most) {
        return n.size()<=most?n:n.substr(0,most-11)+".."+n.substr(n.size()-9);
    }
    void say(int at,const char* note) {
        std::vector<std::string> names;
        for(const auto& e:files_) names.push_back(e.folder?fit(e.name,22)+" >":(e.path==chosen_?"* ":"")+fit(e.name,24));
        std::string place="All drives";
        if(!dir_.empty()) {
            place=dir_;
            size_t longest=0;                                     // "/media/usb/Trips" reads as "usb/Trips"
            for(const auto& d:drives())
                if(d.path.size()>longest && (dir_==d.path || dir_.compare(0,d.path.size()+1,d.path+"/")==0)) { longest=d.path.size(); place=d.name+dir_.substr(longest); }
            if(place.size()>31) place=".."+place.substr(place.size()-29);   // a parameter's text holds 32
        }
        const std::string title=!bad_.empty()?fit(leaf(bad_),18)+" (cannot read)":chosen_.empty()?std::string():fit(leaf(chosen_),24)+note;
        std::lock_guard<std::mutex> l(lock_);
        title_=title; place_=place;
        count_=files_.empty()?"0":std::to_string(at+1)+"/"+std::to_string(files_.size());
        names_.swap(names);
        total_.store(int(names_.size()));
    }
    void load(int at,const char*& note) {
        chosen_=files_[size_t(at)].path;
        loaded=plate.read(chosen_);
        note=loaded?"":" (cannot read)";
        if(loaded) follow(chosen_);
    }
    // The knob shows the file just painted, or None when it is not in the Banks folder.
    void follow(const std::string& file) {
        const int place=shelf_.find(file);
        { std::lock_guard<std::mutex> l(lock_); bankFile_=place?file:std::string(); }
        bankKnob_.set(place); setKnob.store(place);
    }
    // A project brings the knob back to its file; a hand on the knob paints one, as tapping a picture does.
    void banks() {
        if(restored_.exchange(false)) {
            if(shelf_.look(folder_)) renamed.store(true);
            std::string file; { std::lock_guard<std::mutex> l(lock_); file=bankFile_; }
            follow(shelf_.path(shelf_.find(file)));
            return;
        }
        if(setKnob.load()>=0) return;          // the audio thread has not moved it yet
        const int n=bankKnob_.turned(knob.load(),false);
        if(n==0 && shelf_.look(folder_)) renamed.store(true);      // back at None: look for new files
        const std::string file=n>0?shelf_.path(n):std::string();
        if(file.empty()) return;
        answers=round.load(); asked=false; banked=true; show=-1;
        loaded=plate.read(file);
        if(loaded) { chosen_=file; std::lock_guard<std::mutex> l(lock_); bankFile_=file; }
        else bad_=file;
        const int at=std::clamp(std::max(find(chosen_),0),0,std::max(0,int(files_.size())-1));
        say(at,""); bad_.clear();
        pick=current_.load();
        ready.store(true);
    }
    void work() {
        shelf_.look(folder_); renamed.store(true);
        for(;;) {
            {
                std::unique_lock<std::mutex> l(lock_);
                wake_.wait_for(l,std::chrono::milliseconds(30),[this]{ return quit_; });
                if(quit_) return;
            }
            if(ready.load()) continue;                            // the last answer has not been taken yet
            banks();
            if(ready.load() || !want_.load()) continue;
            const int what=want_.exchange(0);
            answers=askedIn_.load();
            asked=what!=PhotoScan;
            loaded=false; show=-1; banked=false;
            const char* note="";
            int at=std::max(0,current_.load());
            if(what&(PhotoUp|PhotoDrives)) {
                const std::string from=dir_;
                dir_=what&PhotoDrives?std::string():outside();
                scan();
                show=std::max(0,find(from));                      // the folder just left stays in view
                at=std::max(0,find(chosen_));
            } else if(what&PhotoRow) {
                // A tapped row means the list as it is on the screen, so it is not read again first.
                if(at<int(files_.size()) && files_[size_t(at)].folder) {
                    dir_=files_[size_t(at)].path;
                    scan();
                    show=0; at=std::max(0,find(chosen_));
                } else if(at<int(files_.size())) load(at,note);
            } else {
                scan();
                if(what&(PhotoNext|PhotoLoad)) {
                    // The hidden Next Photo and Load of older projects: the pictures of the open folder, or else Score Studio's.
                    auto first=[&]{ int i=0; while(i<int(files_.size()) && files_[size_t(i)].folder) ++i; return i; };
                    if(first()==int(files_.size())) { dir_=content(); scan(); show=0; }
                    const int n=int(files_.size()), low=first(), was=find(chosen_);
                    if(low<n) {
                        at=std::clamp(was>=0?was:at,low,n-1);
                        if(what&PhotoNext) at=at+1<n?at+1:low;
                        chosen_=files_[size_t(at)].path;
                        if(what&PhotoLoad) load(at,note);
                    }
                } else if(const int was=find(chosen_); was>=0) at=was;
            }
            at=std::clamp(at,0,std::max(0,int(files_.size())-1));
            say(at,note);
            pick=at;
            busy_.store(want_.load()!=0);
            ready.store(true);
        }
    }
};
}
