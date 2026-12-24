// Painted Score • the pictures it can paint from. SPDX-License-Identifier: MIT
// A worker thread lists picture files and decodes the chosen one, so nothing is read on the audio thread. The list is
// read again at every request: a picture copied while the plugin runs shows up at the next tap of Photo or Load.
// Looks in: the plugin's Content folder, and on every drive "Painted Score Photos", "Photos", "Pictures", "DCIM"
// (each with one level of folders inside) and the top of the drive. No stat(): its arm32 ABI broke an earlier plugin.
#pragma once
#include "Plate.h"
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
constexpr int MaxPictures=500;
enum { PhotoScan=1, PhotoNext=2, PhotoLoad=4 };

class Photos {
public:
    // Worker -> audio. Read `pick` and `plate` only while ready is true, then clear it.
    std::atomic<bool> ready{false};
    int pick=0;
    unsigned answers=0;                  // the round of taps this answers: a reload starts a new one
    std::atomic<unsigned> round{0};
    bool loaded=false, asked=false;       // asked: a key was tapped (not the first look on loading)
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
    // UI thread.
    std::string title() { std::lock_guard<std::mutex> l(lock_); return title_; }
    std::string count() { std::lock_guard<std::mutex> l(lock_); return count_; }

private:
    std::string folder_, chosen_, title_="Looking for pictures", count_="-";
    std::vector<std::string> files_;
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
    void add(const std::string& dir,int deeper) {
        DIR* d=opendir(dir.c_str());
        if(!d) return;
        std::vector<std::string> here, inside;
        while(dirent* e=readdir(d)) {
            const std::string n=e->d_name;
            if(n.empty() || n[0]=='.') continue;                  // hidden files, macOS "._" shadows
            const std::string path=dir+"/"+n;
            if(e->d_type==DT_DIR) inside.push_back(path);
            else if(picture(n)) here.push_back(path);
            if(here.size()>=4*MaxPictures) break;
        }
        closedir(d);
        std::sort(here.begin(),here.end(),[](const std::string& a,const std::string& b){ return lower(a)<lower(b); });
        for(auto& p:here) if(int(files_.size())<MaxPictures && std::find(files_.begin(),files_.end(),p)==files_.end()) files_.push_back(p);
        std::sort(inside.begin(),inside.end());
        if(deeper>0) for(auto& p:inside) add(p,deeper-1);
    }
    void drive(const std::string& root) {
        for(const char* n:{"Painted Score Photos","Photos","Pictures","DCIM"}) add(root+"/"+n,1);
        add(root,0);
    }
    void scan() {
        files_.clear();
        add(folder_+"/Content",0);
#if defined(_WIN32)
        add(winfs::documents()+"/Painted Score Photos",1);        // Program Files cannot be written
#else
        auto up=[](const std::string& p){ const size_t k=p.find_last_of('/'); return k==std::string::npos?std::string():p.substr(0,k); };
        const std::string own=up(up(folder_));                    // <drive>/VST2 Plugins/<plugin folder>
        if(!own.empty()) drive(own);
        std::vector<std::string> others;
        if(DIR* d=opendir("/media")) {
            while(dirent* e=readdir(d)) { const std::string n=e->d_name; if(!n.empty() && n[0]!='.') others.push_back("/media/"+n); }
            closedir(d);
        }
        std::sort(others.begin(),others.end());
        for(auto& p:others) if(p!=own) drive(p);
#endif
    }
    void say(int at,const char* note) {
        std::string title="No pictures found", count="0";
        if(!files_.empty()) {
            std::string n=files_[at].substr(files_[at].find_last_of('/')+1);
            if(n.size()>22) n=n.substr(0,12)+".."+n.substr(n.size()-8);
            title=n+note;
            count=std::to_string(at+1)+"/"+std::to_string(files_.size());
        }
        std::lock_guard<std::mutex> l(lock_);
        title_=title; count_=count;
    }
    void work() {
        for(;;) {
            {
                std::unique_lock<std::mutex> l(lock_);
                wake_.wait_for(l,std::chrono::milliseconds(30),[this]{ return quit_; });
                if(quit_) return;
            }
            if(ready.load() || !want_.load()) continue;           // the last answer has not been taken yet
            const int what=want_.exchange(0);
            answers=askedIn_.load();
            scan();
            const int n=int(files_.size());
            int at=std::clamp(current_.load(),0,std::max(0,n-1));
            // The same picture stays chosen when files appear before it.
            const auto found=std::find(files_.begin(),files_.end(),chosen_);
            if(found!=files_.end()) at=int(found-files_.begin());
            if(n && (what&PhotoNext)) at=(at+1)%n;
            const char* note="";
            loaded=false;
            asked=what&(PhotoNext|PhotoLoad);
            if(n) {
                chosen_=files_[at];
                if(what&PhotoLoad) { loaded=plate.read(chosen_); note=loaded?"":" (cannot read)"; }
            }
            say(at,note);
            pick=at;
            busy_.store(want_.load()!=0);
            ready.store(true);
        }
    }
};
}
