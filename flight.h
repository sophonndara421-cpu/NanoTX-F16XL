// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "config.h"
#include "crsf.h"

namespace flight {
inline int bound(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
struct Axis {
    int lo=4095, mid=2048, hi=0;
    bool valid() const { return lo>=0 && hi<=4095 && mid>=200 && mid<=3895 && mid-lo>=200 && hi-mid>=200; }
    int scale(int x) const {
        if (!valid()) return 0;
        x=bound(x,lo,hi);
        return (x-mid)*1024 / (x>=mid ? hi-mid : mid-lo);
    }
};
struct Calibration {
    Axis axis[4];
    bool valid() const { for (auto &a:axis) if (!a.valid()) return false; return true; }
};
// Versioned, checksummed envelope for NVS persistence of a Calibration.
// Any layout or semantics change to Axis/Calibration MUST bump CAL_MAGIC/CAL_VERSION
// so an old blob can never be accepted as a valid new one.
inline constexpr uint32_t CAL_MAGIC = 0x314C4143u; // "CAL1" little-endian
inline constexpr uint16_t CAL_VERSION = 1;
struct CalRecord {
    uint32_t magic;
    uint16_t version;
    uint16_t bytes;
    Calibration cal;
    uint32_t checksum;
};
inline uint32_t checksum32(const void *data, size_t len) {
    const uint8_t *p = static_cast<const uint8_t *>(data);
    uint32_t h = 2166136261u; // FNV-1a
    for (size_t i = 0; i < len; ++i) { h ^= p[i]; h *= 16777619u; }
    return h;
}
inline void seal(CalRecord &r) {
    r.magic = CAL_MAGIC; r.version = CAL_VERSION; r.bytes = sizeof(r.cal);
    r.checksum = checksum32(&r.cal, sizeof(r.cal));
}
inline bool verify(const CalRecord &r) {
    return r.magic == CAL_MAGIC && r.version == CAL_VERSION &&
           r.bytes == sizeof(r.cal) && r.cal.valid() &&
           r.checksum == checksum32(&r.cal, sizeof(r.cal));
}
inline int trimmed(const int *a) {
    int lo=4095, hi=0, sum=0;
    for (int i=0;i<10;i++) { sum+=a[i]; if(a[i]<lo)lo=a[i]; if(a[i]>hi)hi=a[i]; }
    return (sum-lo-hi+4)/8;
}
struct Filter {
    int q8=-1;
    int step(int raw,bool on) {
        if(q8<0 || !on) q8=raw*256;
        else q8+=(raw*256-q8)/(1<<FILTER_SHIFT);
        return (q8+128)/256;
    }
};
// Internal stick units are signed, -1024..1024, exact center 0.
inline int dead(int x,int db) {
    db=bound(db,0,100); x=bound(x,-1024,1024);
    if(x>=-db && x<=db)return 0;
    return (x+(x<0?db:-db))*1024/(1024-db);
}
inline int curve(int x,int expo) {
    expo=bound(expo,0,100);
    return x*(100-expo)/100 + int((int64_t)x*x*x*expo/(100LL*1024*1024));
}
inline int axisFor(int mode,int ch) {
    static const uint8_t table[][4]={{RIGHTX,LEFTY,RIGHTY,LEFTX},{RIGHTX,RIGHTY,LEFTY,LEFTX},
        {LEFTX,LEFTY,RIGHTY,RIGHTX},{LEFTX,RIGHTY,LEFTY,RIGHTX}};
    return table[(mode>=1 && mode<=4 ? mode : 2)-1][ch];
}
inline int input(const HandsetSettings &s,const int *sticks,int ch) {
    int x=sticks[axisFor(s.channelMode,ch)]; return s.reverse[ch] ? -x : x;
}
inline int demand(const HandsetSettings &s,const int *sticks) {
    int x=input(s,sticks,THR);
    // Positive half only with a spring. Conventional throttle has a bottom idle zone.
    int base=s.throttleCentered ? 0 : -1024;
    int cut=base+bound(s.deadband,16,100);
    return x<=cut ? 0 : bound((x-cut)*1024/(1024-cut),0,1024);
}
inline int cyclic(const HandsetSettings &s,const int *sticks,int ch,bool low) {
    low=low && (ch==AIL || ch==ELE);
    int x=curve(dead(input(s,sticks,ch),s.deadband),low?s.lowRateExpo:s.expo[ch]);
    return low ? x*bound(s.lowRatePct,30,100)/100 : x;
}
inline int surface(const HandsetSettings &s,int ch,int x) {
    // +/-800 CRSF counts targets 1000..2000 us. Apply asymmetric limits on physical outputs, not the pre-mix axes.
    int lo=800*bound(s.endpointLow[ch],0,100)/100;
    int hi=800*bound(s.endpointHigh[ch],0,100)/100;
    int delta=bound(x,-1024,1024)*(x<0?lo:hi)/1024 + 800*bound(s.subTrim[ch],-20,20)/100;
    return 992+bound(delta,-lo,hi);
}
inline void mix(const HandsetSettings &s,const int *a,bool low,bool reflex,bool armed,int16_t *out) {
    int roll=cyclic(s,a,AIL,low),pitch=cyclic(s,a,ELE,low);
    int left=roll,right=pitch;
    if(s.elevonMix) {
        roll=roll*bound(s.rollWeight,0,100)/100;
        pitch=pitch*bound(s.pitchWeight,0,100)/100;
        if(reflex) pitch-=bound(s.launchReflexTrim,-20,25)*1024/100;
        left=pitch+roll; right=pitch-roll;
        // Common rescaling retains the requested L:R ratio at diagonal commands.
        int peak=bound(abs(left),1024,4096); if(abs(right)>peak)peak=abs(right);
        left=left*1024/peak; right=right*1024/peak;
        if(s.elevonInvL)left=-left;
        if(s.elevonInvR)right=-right;
    }
    out[AIL]=surface(s,AIL,left); out[ELE]=surface(s,ELE,right);
    out[RUD]=surface(s,RUD,cyclic(s,a,RUD,false));
    int t=curve(demand(s,a),s.expo[THR]);
    out[THR]=armed ? 172+1639*t*bound(s.endpointHigh[THR],0,100)/102400 : 172;
    out[AUX1]=armed?1811:172; out[AUX2]=low?1811:172;
    out[AUX3]=(s.elevonMix && reflex)?1811:172;
    for(int i=7;i<16;i++)out[i]=172;
}
struct ArmLock {
    bool armed=false, timing=false, released=false, candidate=false, wasDown=true;
    uint32_t idleSince=0, pressed=0;
    void reset(){ *this=ArmLock{}; }
    bool update(uint32_t now,bool eligible,bool idle,bool down) {
        // Disarm on the first press, never on release; held-at-boot cannot arm.
        if(armed) { if(down || !eligible) reset(); return false; }
        if(!eligible) { reset(); return false; }
        if(!idle){ timing=false; candidate=false; }
        if(idle && !timing && !down){ idleSince=now; timing=true; }
        if(down && !wasDown) {
            candidate=released && idle && timing && now-idleSince>=500;
            pressed=now;
        }
        bool rejected=false;
        if(!down && wasDown && released) {
            uint32_t dt=now-pressed;
            armed=candidate && idle && dt>=300 && dt<=1500;
            rejected=!armed && dt>=100;
            candidate=false;
        }
        if(!down)released=true;
        wasDown=down;
        return rejected;
    }
};
struct Snapshot { int16_t ch[16]{}; uint32_t sampled=0; };
struct Guard {
    bool trip=false;
    void apply(Snapshot &s,uint32_t now,bool connected) {
        bool stale=uint32_t(now-s.sampled)>50000;
        if(stale || !connected)trip=true;
        else if(s.ch[AUX1]==172)trip=false;
        if(stale) s.ch[AIL]=s.ch[ELE]=s.ch[RUD]=992;
        if(trip || s.ch[AUX1]!=1811) { s.ch[AUX1]=172; s.ch[THR]=172; }
    }
};
inline uint32_t advance(uint32_t due,uint32_t now,uint32_t period,uint32_t &missed) {
    uint32_t next=due+period;
    if(int32_t(next-now)<int32_t(period/2)){++missed;next=now+period;}
    return next;
}
}
