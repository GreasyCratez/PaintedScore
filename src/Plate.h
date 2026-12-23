// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_MAX_DIMENSIONS 8192
#include "third_party/stb_image.h"
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace ps {
// The lowest pair of bits lights the lowest pixel in a four-cell tile.
struct Plate {
    static constexpr int W=64, H=24, N=W*H/4;
    std::array<uint8_t,N> bits{};
    int at(int x,int y) const { return (bits[x*6+y/4] >> (2*(y%4))) & 3; }
    void put(int x,int y,int v) {
        if (x<0 || y<0 || x>=W || y>=H) return;
        auto& b=bits[x*6+y/4];
        const int shift=2*(y%4);
        b=uint8_t((b & ~(3<<shift)) | (v<<shift));
    }
    // Ink that never darkens what is already there (soft edges, stacked copies).
    void lift(int x,int y,int v) { if(x>=0 && y>=0 && x<W && y<H && at(x,y)<v) put(x,y,v); }
    // Brushes: Fine, Wide, Triad, Dash, Fat, Soft, Octave.
    void stamp(int a,int b,int ink,int size) {
        put(a,b,ink);
        if(size==1) { put(a,b-1,ink); put(a,b+1,ink); }
        if(size==2) { put(a,b+4,ink); put(a,b+7,ink); }
        if(size==3) for(int j=1;j<4;++j) put(a+j,b,ink);
        if(size==4) for(int i=-1;i<2;++i) for(int j=-1;j<2;++j) put(a+i,b+j,ink);
        if(size==5) for(int i=-1;i<2;++i) for(int j=-1;j<2;++j) if(i||j) {
            if(ink) lift(a+i,b+j,ink-1); else put(a+i,b+j,0);
        }
        if(size==6) put(a,b+12,ink);
    }
    void line(int x0,int y0,int x,int y,int ink,int size) {
        const int n=std::max({1,std::abs(x-x0),std::abs(y-y0)});
        for(int i=0;i<=n;++i) stamp((x0*(n-i)+x*i+n/2)/n,(y0*(n-i)+y*i+n/2)/n,ink,size);
    }
    void box(int x0,int y0,int x1,int y1,int ink) {
        for(int x=std::min(x0,x1);x<=std::max(x0,x1);++x)
            for(int y=std::min(y0,y1);y<=std::max(y0,y1);++y) put(x,y,ink);
    }
    // The ellipse that fills the rectangle between two corners, as an outline without gaps.
    void ring(int x0,int y0,int x1,int y1,int ink,int size) {
        if(x0>x1) std::swap(x0,x1);
        if(y0>y1) std::swap(y0,y1);
        const float cx=.5f*(x0+x1), cy=.5f*(y0+y1), rx=.5f*(x1-x0), ry=.5f*(y1-y0);
        if(rx<.5f || ry<.5f) { line(x0,y0,x1,y1,ink,size); return; }
        for(int x=x0;x<=x1;++x) {
            const float t=(x-cx)/rx, d=ry*std::sqrt(std::max(0.f,1-t*t));
            stamp(x,int(std::lround(cy-d)),ink,size); stamp(x,int(std::lround(cy+d)),ink,size);
        }
        for(int y=y0;y<=y1;++y) {
            const float t=(y-cy)/ry, d=rx*std::sqrt(std::max(0.f,1-t*t));
            stamp(int(std::lround(cx-d)),y,ink,size); stamp(int(std::lround(cx+d)),y,ink,size);
        }
    }
    // Move the whole drawing. Time wraps round, pitch falls off the edge.
    void shift(int dx,int dy) {
        const Plate old=*this;
        for(int x=0;x<W;++x) for(int y=0;y<H;++y)
            put((x+dx+W)%W,y,(y-dy>=0 && y-dy<H)?old.at(x,y-dy):0);
    }
    void flip() { const Plate old=*this; for(int x=0;x<W;++x) for(int y=0;y<H;++y) put(x,H-1-y,old.at(x,y)); }
    // A halo one step dimmer round every mark, like light through scratched mastic.
    void glow() {
        const Plate old=*this;
        for(int x=0;x<W;++x) for(int y=0;y<H;++y) if(const int v=old.at(x,y)) {
            lift(x-1,y,v-1); lift(x+1,y,v-1); lift(x,y-1,v-1); lift(x,y+1,v-1);
        }
    }

    // Only the constructor calls this. Reject oversized files before decompression.
    bool read(const std::string& file) {
        FILE* f=std::fopen(file.c_str(),"rb");
        if(!f) return false;
        long bytes=std::fseek(f,0,SEEK_END)==0 ? std::ftell(f) : -1;
        if(bytes<1 || bytes>12*1024*1024) { std::fclose(f); return false; }
        std::rewind(f);
        std::vector<uint8_t> data(static_cast<size_t>(bytes));
        bool ok=std::fread(data.data(),1,data.size(),f)==data.size();
        std::fclose(f);
        int w,h,c;
        if(!ok || !stbi_info_from_memory(data.data(),int(bytes),&w,&h,&c)
           || w<1 || h<1 || w>8192 || h>8192 || w*h>4194304) return false;
        auto* px=stbi_load_from_memory(data.data(),int(bytes),&w,&h,&c,2);
        if(!px) return false;
        for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
            int l=x*w/W, r=std::max(l+1,(x+1)*w/W);
            int t=y*h/H, b=std::max(t+1,(y+1)*h/H);
            unsigned sum=0;
            for(int j=t;j<b;++j) for(int i=l;i<r;++i) {
                auto* p=px+2*(j*w+i);
                sum+=(p[0]*p[1]+127)/255;
            }
            int avg=int(sum)/((r-l)*(b-t));
            put(x,H-y-1,(avg+42)/85);
        }
        stbi_image_free(px);
        return true;
    }
};

inline Plate factory(int mode) {
    Plate a;
    for(int x=0;x<64;++x) {
        float t=x*6.2831853f/64;
        int j=x%8;
        switch(mode) {
        case 0: // Long amber lines under three slowly crossing ribbons of light.
            a.put(x,0,3); a.put(x,1,x<32?2:1); a.put(x,3,1);
            for(int k=0;k<3;++k) {
                int y=10+3*k+int(std::round(5*std::sin(t*(k+1)+k)));
                a.put(x,y,(x/8+k)%3==0?2:1);
            }
            a.put(x,2,1+int(1+std::sin(t))); break;
        case 1: {
            const int notes[]={0,4,7,11,9,4,14,7};
            int y=notes[x/8];
            if(j<7) { a.put(x,y,3-j/3); a.put(x,y+7,2-j/4); }
            if(j<3) a.put(x,0,1);
            break;
        }
        case 2:
            for(int k=0;k<4;++k)
                a.put(x,3+k*5+int(std::round(3*std::cos(t*(k+1)))),k==1?3:2);
            break;
        case 3:
            a.put(x,0,j<4?3:1);
            for(int y=1;y<24;++y) if((x+y)%8<2 || j==0) a.put(x,y,j?1:2);
            break;
        case 4:
            for(int k=0;k<6;++k)
                a.put(x,2+k*3+int(std::round((k+1)*std::sin(t))),k%2+1);
            break;
        case 5: {
            const int seq[]={0,2,4,6,7,9,11,13,15,13,11,9,7,4,3,1};
            int y=seq[x/4];
            a.put(x,y,3-j%4); a.put(x,y+5,1); break;
        }
        case 6: { // Eight plucked bass figures. The upper rows shut before the lower ones.
            const int root[]={0,0,2,0,1,0,3,1};
            const int y=root[x/8];
            if(j<7) a.put(x,y,3);
            for(int k=1;k<6-j;++k) a.put(x,(y+1)*(k+1)-1,k<3?2:1);
            break;
        }
        }
    }
    return a;
}
} // namespace ps
