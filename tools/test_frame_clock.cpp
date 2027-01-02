// The browser loop's 60 Hz clock (tools/frame_clock.hpp), run by tools/test_frame_clock.mjs.
// DISPLAY-01: 60 ticks a second at any refresh rate. DISPLAY-02: display frames between ticks
// fall evenly, even with the timestamps a few milliseconds off.
#include "frame_clock.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <vector>
static int frame(FrameClock &clock,double now,int limit=FrameClock::max_ticks){
    clock.advance(now);int n=0;
    while(n<limit && clock.due()){clock.take();++n;}
    return n;
}
// Timestamps up to `jitter` ms either way, the same sequence every run.
static double noise(uint32_t &seed,double jitter){seed=seed*1664525u+1013904223u;return ((seed>>8)/16777216.0*2-1)*jitter;}
static double unit(uint32_t &seed){return (noise(seed,1)+1)/2;}
// A display's callbacks: when each came and which refresh it was, and the loop's first call,
// which comes from a timer at any point of a refresh.
struct Display{std::vector<double> times;std::vector<long> refresh;double first=0;};
// `hz` with timestamps as in the pane (notes/31): mostly on time, runs of 1-4 frames up to `late`
// ms late that then catch up, and `drops` of the refreshes with no callback. At 120 Hz 71% of the
// intervals come 7-9 ms apart, 13% 4-7 ms and 15% 9-12 ms (the pane: about 70, 13 and 16%).
static Display display(double hz,double seconds,uint32_t seed,double late,double drops){
    Display d;double offset=0;int run=0;
    // Spread nearby seeds (the generator's first values for 1, 2, 3 ... are almost equal).
    seed=(seed+0x9E3779B9u)*0x85EBCA6Bu;seed^=seed>>13;seed*=0xC2B2AE35u;seed^=seed>>16;
    d.first=1000-unit(seed)*1000/hz;
    for(long i=0;i<std::lround(hz*seconds);++i){
        if(run>0)--run;
        else if(unit(seed)<0.28){offset=0.7+unit(seed)*(late-0.7);run=(int)(unit(seed)*4);}
        else offset=0;
        const double t=1000+i*1000.0/hz+offset+noise(seed,0.2);
        if(unit(seed)<drops)continue;
        d.times.push_back(t);d.refresh.push_back(i);
    }
    return d;
}
// Plays `d`, counting from callback `from` on: ticks, and pictures (callbacks that ran a tick)
// not `per_step` refreshes after the one before, leaving out those just after a dropped refresh.
struct Played{unsigned ticks=0,pictures=0,uneven=0;};
static Played play(FrameClock &clock,const Display &d,size_t from,long per_step){
    Played p;long last=-1,drop=-1000;
    frame(clock,d.first);
    for(size_t i=0;i<d.times.size();++i){
        if(i && d.refresh[i]!=d.refresh[i-1]+1)drop=d.refresh[i];
        const int n=frame(clock,d.times[i]);
        if(i<from){if(n)last=d.refresh[i];continue;}
        p.ticks+=n;
        if(!n)continue;
        ++p.pictures;
        if(last>=0 && d.refresh[i]-drop>2*per_step && d.refresh[i]-last!=per_step)++p.uneven;
        last=d.refresh[i];
    }
    return p;
}
int main(){
    {   // A zero-origin timestamp is a valid display timestamp, not an initialization sentinel.
        FrameClock zero, shifted;
        for(int i=0;i<3;++i){
            const double offset=i*FrameClock::step/2;
            const int expected=i%2==0?1:0;
            assert(frame(zero,offset)==expected);
            assert(frame(shifted,1000+offset)==expected);
        }
    }
    for(unsigned hz:{60u,75u,90u,120u,144u,165u,180u,240u}){
        FrameClock clock;unsigned ticks=0;
        for(unsigned i=0;i<hz*10;++i)ticks+=frame(clock,1000+i*1000.0/hz);
        assert(ticks==600);
        // Locked where a tick is a whole number of refreshes.
        const int k=hz%60==0?(int)(hz/60):0;
        assert(clock.per_step==k);
    }
    for(double jitter:{0.0,1.0,2.0}){
        uint32_t seed=1;
        FrameClock at60;std::vector<int> per60;
        for(unsigned i=0;i<600;++i)per60.push_back(frame(at60,1000+i*1000.0/60+noise(seed,jitter)));
        for(int n:per60)assert(n==1);
        FrameClock at120;std::vector<int> per120;
        for(unsigned i=0;i<1200;++i)per120.push_back(frame(at120,1000+i*1000.0/120+noise(seed,jitter)));
        for(size_t i=1;i<per120.size();++i)assert(per120[i]+per120[i-1]==1);
    }
    {   // A dropped display frame at 60 Hz runs two ticks; a long stall at most four, and the rest
        // is not owed afterwards.
        FrameClock clock;frame(clock,1000);
        assert(frame(clock,1000+2000.0/60)==2);
        assert(clock.advance(5000)>1000 && clock.remaining==FrameClock::max_ticks*FrameClock::step);
        int n=0;while(clock.due()){clock.take();++n;}
        assert(n==4 && frame(clock,5000+1000.0/60)==1);
    }
    {   // Paused or hidden: no debt carried into the next frame.
        FrameClock clock;frame(clock,1000);clock.advance(1100);clock.reset();
        assert(!clock.due() && frame(clock,1100+1000.0/60)==1);
    }
    {   // A paused clock may receive no callbacks until it resumes.
        for(bool lock:{true,false}){
            FrameClock clock;clock.set_lock(lock);
            assert(frame(clock,1000)==1);
            clock.reset();clock.reset();
            assert(!clock.due() && clock.lock_enabled==lock);
            const double owed=clock.advance(5000);
            assert(std::fabs(owed-FrameClock::step)<1e-6);
            assert(clock.due());clock.take();assert(!clock.due());
        }
    }
    {   // Preserve the learned refresh lock, but do not count paused refreshes.
        FrameClock clock;double now=1000;
        for(int i=0;i<600;++i){now+=FrameClock::step/2;frame(clock,now);}
        assert(clock.per_step==2);
        clock.reset();clock.reset();now+=5000;
        assert(!clock.due());
        const double owed=clock.advance(now);
        assert(std::fabs(owed-FrameClock::step)<1e-6);
        assert(clock.due());clock.take();assert(!clock.due() && clock.per_step==2);
        assert(frame(clock,now+FrameClock::step/2)==0);
        assert(frame(clock,now+FrameClock::step)==1 && clock.per_step==2);
    }
    {   // Isolated resumed callbacks are not measurements of display refreshes.
        FrameClock clock;double now=1000;
        for(int i=0;i<600;++i){now+=FrameClock::step/2;frame(clock,now);}
        assert(clock.per_step==2);
        for(int i=0;i<300;++i){
            clock.reset();now+=5000;
            assert(frame(clock,now)==1 && clock.per_step==2);
        }
    }
    // The refresh lock. With timestamps a few ms late and refreshes dropped, the locked clock
    // keeps every picture `k` refreshes apart, whatever the phase of the loop's first call;
    // counting time moves some by a refresh, at some phases (at 120 Hz about 16% of pictures
    // over 60 phases, up to 41% at one).
    for(unsigned hz:{60u,120u,240u}){
        const long k=std::lround(hz/60.0);
        const size_t from=hz*2u;
        const double late=std::min(4.3,0.6*1000/hz);
        unsigned pictures=0,uneven=0,phases=0;
        for(uint32_t seed=1;seed<=12;++seed){
            const Display d=display(hz,30,seed,late,0.015);
            FrameClock locked;const Played a=play(locked,d,from,k);
            FrameClock timed;timed.set_lock(false);const Played b=play(timed,d,from,k);
            assert(locked.per_step==k && timed.per_step==0 && a.uneven==0);
            // Still 60 ticks a second (counted from the callback before `from`, whose gap the
            // first counted ticks cover).
            const double seconds=(d.times.back()-d.times[from-1])/1000;
            assert(std::fabs(a.ticks-seconds*60)<=2);
            pictures+=b.pictures;uneven+=b.uneven;phases+=b.uneven>0;
        }
        std::printf("%u Hz, 12 phases: locked none a refresh off; by time %u of %u pictures, at %u phases\n",hz,uneven,pictures,phases);
        if(hz==120u)assert(uneven*20>pictures && phases>=3);
    }
    {   // 60 Hz with timestamps up to 4 ms off: one tick a frame once locked (by time, the 4 ms
        // allowance covers 2 ms either way).
        uint32_t seed=7;FrameClock clock;std::vector<int> per;
        for(unsigned i=0;i<1200;++i)per.push_back(frame(clock,1000+i*1000.0/60+noise(seed,4)));
        assert(clock.per_step==1);
        for(size_t i=120;i<per.size();++i)assert(per[i]==1);
    }
    {   // A 119.88 Hz display: still 60 ticks a second of real time, a tick moved by a refresh
        // about every 8 s.
        FrameClock clock;const double hz=120/1.001;unsigned ticks=0;long last=-1;unsigned uneven=0;
        const long n=std::lround(hz*120);
        for(long i=0;i<n;++i){
            const int t=frame(clock,1000+i*1000.0/hz);
            if(i<240)continue;
            ticks+=t;
            if(t){if(last>=0 && i-last!=2)++uneven;last=i;}
        }
        const double seconds=(n-1-239)/hz;
        assert(clock.per_step==2 && std::fabs(ticks-seconds*60)<=2 && uneven<=(unsigned)(seconds/6));
        std::printf("119.88 Hz: %u ticks in %.1f s, %u uneven\n",ticks,seconds,uneven);
    }
    {   // The display changes from 120 to 144 Hz and back to 60 Hz: the lock follows, and the
        // game keeps 60 ticks a second throughout.
        FrameClock clock;double t=1000;unsigned ticks=0;
        for(int i=0;i<1200;++i){t+=1000.0/120;ticks+=frame(clock,t);}
        assert(clock.per_step==2);
        const double from=t;unsigned after=0;
        for(int i=0;i<1440;++i){t+=1000.0/144;after+=frame(clock,t);}
        assert(clock.per_step==0 && std::abs((int)after-600)<=2);
        after=0;
        for(int i=0;i<600;++i){t+=1000.0/60;after+=frame(clock,t);}
        assert(clock.per_step==1 && std::abs((int)after-600)<=2);
        (void)from;(void)ticks;
    }
    {   // Switched off, the clock counts time again at once.
        FrameClock clock;double t=1000;
        for(int i=0;i<600;++i){t+=1000.0/120;frame(clock,t);}
        assert(clock.per_step==2);clock.set_lock(false);
        for(int i=0;i<600;++i){t+=1000.0/120;frame(clock,t);}
        assert(clock.per_step==0);clock.set_lock(true);
        for(int i=0;i<600;++i){t+=1000.0/120;frame(clock,t);}
        assert(clock.per_step==2);
    }
    std::puts("FRAME_CLOCK_OK");
}
