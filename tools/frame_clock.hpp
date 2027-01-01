#ifndef TH175_FRAME_CLOCK_HPP
#define TH175_FRAME_CLOCK_HPP
// The browser loop's game clock (tools/entry_probe.cpp browser_frame; DISPLAY-01, -02, notes/31):
// the game runs 60 ticks a second at any display refresh rate. Each display frame adds its time
// to what is owed, counted on the display frame's own timestamp, and each tick takes one 60 Hz
// step from it. tools/test_frame_clock.cpp checks it at 60-240 Hz.
//
// Refresh lock (notes/31 "提交间隔"): on a display that refreshes a whole number of times per
// tick (60, 120, 180, 240 Hz), a display frame adds whole refreshes instead of its measured time,
// so ticks fall on every k-th refresh. In the pane at 120 Hz the timestamps run up to about 4.3 ms
// late for a few frames and then catch up; counted as time, that moves a tick to the neighbouring
// refresh and shows pictures 8 and 25 ms apart. Refreshes are counted against an estimate of when
// the display refreshed, which follows the earliest timestamps: a frame up to 0.7 of a refresh
// late counts one, a gap of two or more refreshes (a dropped one) counts them all. What the count
// gains or loses against real time is credited back once it reaches max(1.5 refreshes, 12 ms),
// so the game still runs 60 ticks a second (on a 119.88 Hz display that moves a tick by one
// refresh about every 8 s). Other rates (75, 90, 144 Hz ...) keep the time count.
#include <algorithm>
#include <cmath>
struct FrameClock {
    static constexpr double step=1000.0/60.0;
    // At most four ticks are owed: a hidden tab or a long stall is not replayed afterwards.
    static constexpr int max_ticks=4;
    // A tick is due within `slack` of its time and the difference carries over: on a 120 Hz
    // display two callbacks make 16.67 ms give or take timer jitter, and an exact test flips
    // between one and two callbacks per tick, presenting frames 8 and 25 ms apart.
    static constexpr double slack=4.0;
    // Locking: the refresh interval, measured over windows of `window` refreshes, must be within
    // 3% of step/k for two windows in a row; the lock is released after two windows beyond 8% or
    // at another k. Over a window the timestamps' jitter cancels out but for its two ends.
    static constexpr int window=60,windows_to_lock=2,max_refreshes=8;
    static constexpr double lock_fit=0.03,unlock_fit=0.08;
    // How late a timestamp may come and still count as the refresh it belongs to (in refreshes).
    static constexpr double late=0.7;
    double last=0,remaining=0;
    bool started=false;
    bool lock_enabled=true;
    int per_step=0;          // refreshes per tick while locked, 0 when counting time
    double period=0;         // the refresh interval over the last window (ms)
    double vsync=0;          // estimated time of the last refresh counted while locked
    double skew=0;           // display time not yet credited while locked (ms), from the pulls
    double rough=0;          // a quick estimate of the interval, to count refreshes in a window
    double span=0;long counted=0;
    int candidate=0,steady=0,strays=0;
    // A display frame at `now` (ms). Returns what is owed before the cap, which the loop uses
    // to tell a hitch from a device that cannot keep up.
    double advance(double now){
        const bool continuous=started;
        if(!started){last=now-step;if(per_step)vsync=last;started=true;}
        const double gap=std::max(0.0,now-last);
        last=now;
        if(continuous)observe(gap,now);
        double credit=gap;
        if(per_step){
            const double nominal=step/per_step;
            // Counted in nominal refreshes: over one window the measured interval is off by up to
            // about 1% (the jitter at its two ends), a display a little off its nominal rate
            // (119.88 Hz) much less, and the estimate follows that difference.
            const long refreshes=std::max(1L,(long)std::floor((now-vsync)/nominal+1-late));
            vsync+=refreshes*nominal;
            // Pulled at once towards an early timestamp, slowly towards late ones. These pulls
            // are what the count gains or loses on real time; the timestamps' own jitter is not.
            const double off=now-vsync,pull=off<0?off*0.5:off*0.02;
            vsync+=pull;
            credit=refreshes*nominal;
            skew+=pull;
            const double limit=std::max(1.5*nominal,12.0);
            if(skew>limit){credit+=nominal;skew-=nominal;}
            else if(skew<-limit){credit-=nominal;skew+=nominal;}
        }
        const double owed=remaining+credit;
        remaining=std::min(max_ticks*step,owed);
        return owed;
    }
    bool due()const{return remaining+(per_step?step/per_step*0.5:slack)>=step;}
    void take(){remaining-=step;}
    // Paused or hidden: that time is not owed.
    void reset(){remaining=0;skew=0;started=false;}
    // The refresh lock on or off (Module._th175_frame_lock, to compare it with the time count).
    void set_lock(bool on){lock_enabled=on;if(!on){per_step=0;steady=0;strays=0;skew=0;}}
private:
    void observe(double gap,double now){
        if(gap<=0 || gap>100)return;
        rough=rough?rough*0.9+std::min(gap,rough*1.5)*0.1:gap;
        span+=gap;counted+=std::max(1L,(long)std::floor(gap/rough+1-late));
        if(counted<window)return;
        period=span/counted;span=0;counted=0;
        const int k=(int)std::lround(step/period);
        const double off=k>=1 && k<=max_refreshes?std::fabs(k*period-step)/step:1;
        if(per_step){
            if(k==per_step && off<=unlock_fit){strays=0;return;}
            if(++strays<windows_to_lock)return;
            per_step=0;strays=0;steady=0;skew=0;
            return;
        }
        if(!lock_enabled || off>lock_fit){steady=0;return;}
        if(k!=candidate){candidate=k;steady=0;}
        if(++steady<windows_to_lock)return;
        // This frame is taken as on time and what was owed before it is rounded to whole
        // refreshes: from here on ticks fall on refreshes.
        const double nominal=step/k;
        const long refreshes=std::max(1L,(long)std::floor(gap/nominal+1-late));
        per_step=k;vsync=now-refreshes*nominal;skew=0;steady=0;strays=0;
        remaining=std::round(remaining/nominal)*nominal;
    }
};
#endif
