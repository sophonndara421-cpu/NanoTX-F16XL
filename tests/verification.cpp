// SPDX-License-Identifier: GPL-3.0-or-later
#include "flight.h"
#include "elrs.h"
#include <Preferences.h>
#include <fstream>
#include <sstream>
#include <cmath>
#include <random>
using namespace flight;
using Bytes=std::vector<uint8_t>;
uint8_t crc(const Bytes& f){
    uint8_t c=0;
    for(size_t i=2;i+1<f.size();++i){c^=f[i];for(int j=0;j<8;++j)c=(c<<1)^((c&128)?0xd5:0);}
    return c;
}
Bytes packet(Bytes body){Bytes f={0xea,uint8_t(body.size()+1)}; f.insert(f.end(),body.begin(),body.end());f.push_back(0); f.back()=crc(f);return f;}
void send(CRSF &r,const Bytes& f){for(uint8_t b:f)Serial0.rx.push_back(b);r.crsfReadTelemetry();}
extern uint8_t crsf_crc8(const uint8_t *,uint8_t);
void protocol(){
    CRSF r{};r.begin(20,21);std::mt19937 gen(177);
    for(int i=0;i<256;i++){
        uint8_t x=uint8_t(i);assert(crsf_crc8(&x,1)==packet({x}).back());
    }
    puts("PASS all 256 polynomial 0xD5 table entries vs independent bit algorithm");
    for(int i=0;i<10000;i++){
        int16_t v[16];for(auto &n:v)n=172+gen()%1640;
        v[i%16]=172;v[(i+1)%16]=1811;v[(i+2)%16]=992;
        r.crsfSendChannels(v);const auto &p=Serial0.tx;
        assert(p.size()==26 && p[0]==0xee && p[1]==24 && p[2]==0x16 && crc(p)==p.back());
        for(int k=0;k<16;k++)for(int j=0;j<11;j++){int bit=11*k+j;assert(((p[3+bit/8]>>(bit%8))&1)==((v[k]>>j)&1));}
    }
    puts("PASS 10000 x 16 channels: bitwise packing, independent D5 CRC, framing");
    auto b=packet({8,0,168,1,2,1,2,3,72});
    send(r,{1,0,0xea,0xff,0xc8,1,0xea,0xea});us+=15000;
    send(r,{0xea,10,8});us+=15000;
    auto bad=b;bad.back()^=4;send(r,bad);assert(r.crcErrorCount==1 && !r.rxBattery.active);
    send(r,packet({8,0,167}));assert(!r.rxBattery.active);
    for(uint8_t n:b){us+=4000;send(r,{n});}
    assert(r.rxBattery.active && fabs(r.rxBattery.voltageV-16.8)<.001 && fabs(r.rxBattery.currentA-25.8)<.001 && r.rxBattery.capacityMah==0x10203 && r.rxBattery.remainingPct==72);
    auto stats=packet({0x14,60,80,97,250,0,4,3,70,98,253});
    for(int i=0;i<6;i++){us+=1000000;send(r,stats);}
    assert(r.telemetryActive && r.linkStats.uplinkLQ==97 && r.linkStats.uplinkSNR==-6 && r.rxBattery.active);
    us+=600000;send(r,stats);assert(!r.rxBattery.active);
    us+=1100000;r.crsfReadTelemetry();assert(!r.telemetryActive && r.moduleConnected);
    us+=1000000;r.crsfReadTelemetry();assert(!r.moduleConnected);
    puts("PASS fragmented, truncated, noisy, corrupt and stale frames; ER6 0x08 and link stats");
    auto sync=[&](uint32_t base,int lag){Bytes f={0x3a,0xea,0xee,0x10};for(uint32_t n:{base*10,uint32_t(lag*10)})for(int j=24;j>=0;j-=8)f.push_back(n>>j);send(r,packet(f));};
    send(r,packet({0x3a,0xea,0xee,0x10,0,0,78,32,0,0,0}));assert(!r.crsfShotLocked);
    sync(900,30);assert(!r.crsfShotLocked);
    for(auto base:{2000,4000})for(int lag:{-450,0,300}){sync(base,lag);assert(r.crsfShotLocked && r.crsfNextInterval()==unsigned(base+lag) && r.crsfNextInterval()==unsigned(base));}
    us+=1000001;assert(r.crsfNextInterval()==2000 && !r.crsfShotLocked);
    uint32_t slips=0;assert(advance(0xffffff00,0xffffff10,2000,slips)==1744 && !slips);assert(advance(10,3000,2000,slips)==5000 && slips==1);
    puts("PASS 250/500 Hz timing feedback +/- offsets, one-shot consumption, expiry, wrap and overrun");
}
void queueDropsTest(){
    CRSF r{};r.begin(20,21);
    auto command=packet({0x2d,1,2});
    auto response=packet({0x29,1,2});
    for(int i=0;i<7;i++){r.crsfQueuePacket(command.data(),command.size());send(r,response);}
    assert(r.commandQueueDropCount==0 && r.telemetryQueueDropCount==0);
    r.crsfQueuePacket(command.data(),command.size());send(r,response);
    assert(r.commandQueueDropCount==1 && r.telemetryQueueDropCount==1);
    r.begin(20,21);
    assert(r.commandQueueDropCount==0 && r.telemetryQueueDropCount==0);
    puts("PASS CRSF queue overflow counters and reset");
}
void passthroughStateTest(){
    CRSF r{};r.begin(20,21);
    send(r,packet({0x14,60,80,97,250,0,4,3,70,98,253}));
    send(r,packet({8,0,168,1,2,1,2,3,72}));
    assert(r.moduleConnected && r.telemetryActive && r.rxBattery.active);
    r.passthroughBegin(115200);
    assert(!r.moduleConnected && !r.telemetryActive && !r.rxBattery.active);
    r.passthroughEnd();
    puts("PASS passthrough clears stale link state");
}
void controlsTest(){
    Handset h{};h.loadGlobalSettings(true);auto &s=h.globalSettings;auto &m=h.handsetSettingsMenu;
    assert(s.elevonMix && s.channelMode==2 && s.throttleCentered && s.adcFilter && s.deadband==25 && s.rollWeight==75);
    assert(m.paramCount<48 && m.findParamByLabel("Thr Trim")==-1 && m.findParamByLabel("Thr Low")==-1);
    for(int i=0;i<m.paramCount;i++)assert(strlen(m[i].label)<=15);
    m.selectedParam=m.findParamByLabel("Ail Trim");m.editValue=-7;h.saveGlobalSettings();assert(s.subTrim[0]==-7);s.subTrim[0]=0;
    // A non-channel label must never leak into the channel branch
    m.selectedParam=m.findParamByLabel("ADC Filter");m.editValue=0;h.saveGlobalSettings();
    assert(s.subTrim[0]==0 && s.subTrim[3]==0 && s.reverse[3]==false && s.endpointHigh[3]==100);
    m.selectedParam=m.findParamByLabel("ADC Filter");m.editValue=1;h.saveGlobalSettings();assert(s.adcFilter);
    printf("PASS %d settings slots, signed NVS save/reload, no motor subtrim\n",m.paramCount);
    Axis a{450,1800,3650};assert(a.valid() && a.scale(1800)==0 && a.scale(0)==-1024 && a.scale(4095)==1024 && a.scale(1125)==-512);
    a.lo=1790;assert(!a.valid());int v[]={0,4095,1711,1711,1711,1711,1711,1711,1711,1711};assert(trimmed(v)==1711);
    Filter f;assert(f.step(0,true)==0 && f.step(400,true)==100 && f.step(0,true)==75 && f.step(1000,false)==1000);
    for(int x=-25;x<=25;x++)assert(dead(x,25)==0);
    assert(dead(1024,25)==1024 && dead(-1024,25)==-1024 && curve(512,35)<curve(512,25));
    puts("PASS asymmetric calibration, invalid span, trimmed mean, initialized EMA, deadband, cubic expo");
    int input[4]{};int16_t out[16]{};
    for(int mode=1;mode<=4;mode++){
        s.channelMode=mode;int ti=mode%2?RIGHTY:LEFTY;int ai=mode<=2?RIGHTX:LEFTX;
        for(bool rev:{false,true})for(bool center:{false,true}){
            s.reverse[THR]=rev;s.throttleCentered=center;
            for(int x=-1024;x<=1024;x++){
                input[ti]=rev?-x:x;mix(s,input,false,false,false,out);assert(out[2]==172 && out[4]==172);
                mix(s,input,false,false,true,out);assert(out[4]==1811 && out[2]>=172 && out[2]<=1811);
                if(x<= (center?25:-999))assert(out[2]==172);
                if(x==1024)assert(out[2]==1811);
            }input[ti]=0;
        }
        input[ai]=1024;mix(s,input,false,false,false,out);assert(out[0]==1592 && out[1]==392);
        mix(s,input,true,false,false,out);assert(out[0]>992 && out[0]<1592 && out[1]<992);
        s.elevonInvL=s.elevonInvR=true;mix(s,input,false,false,false,out);assert(out[0]==392 && out[1]==1592);
        s.elevonInvL=s.elevonInvR=false;input[ai]=0;
    }
    s.channelMode=2;mix(s,input,false,true,false,out);assert(out[0]==out[1] && out[1]<992);
    input[RIGHTY]=-1024;mix(s,input,false,false,false,out);assert(out[0]==192 && out[1]==192);
    s.elevonInvL=true;mix(s,input,false,false,false,out);assert(out[0]==1792 && out[1]==192);
    s.elevonInvL=false;s.elevonInvR=true;mix(s,input,false,false,false,out);assert(out[0]==192 && out[1]==1792);
    s.elevonInvR=false;input[RIGHTX]=1024;mix(s,input,false,false,false,out);
    assert(out[1]==192 && abs((992-out[0])*7-800)<8); // -1 : -7 preserved at corner
    input[RIGHTY]=0;
    s.elevonMix=false;input[RIGHTX]=1024;mix(s,input,false,true,false,out);assert(out[0]==1792 && out[1]==992);
    s.elevonMix=true;s.endpointLow[0]=70;s.endpointHigh[0]=80;s.subTrim[0]=9;
    for(int x=-1024;x<=1024;x+=8)for(int y=-1024;y<=1024;y+=8){input[RIGHTX]=x;input[RIGHTY]=y;mix(s,input,false,true,false,out);assert(out[0]>=432 && out[0]<=1632 && out[1]>=192 && out[1]<=1792);}
    puts("PASS four stick modes, full/spring/reversed throttle, AETR, delta, rate, reflex and 66049 endpoint combinations");
    ArmLock l;l.update(0,true,true,true);l.update(1000,true,true,false);assert(!l.armed);
    l.update(1600,true,true,true);l.update(1750,true,false,true);l.update(2000,true,true,false);assert(!l.armed);
    l.update(2400,true,true,true);l.update(2900,true,true,false);assert(!l.armed);
    l.update(3500,true,true,true);l.update(3900,true,true,false);assert(l.armed);
    l.update(4000,true,false,true);assert(!l.armed);l.update(4800,true,true,false);assert(!l.armed);
    l.update(5400,false,true,true);l.update(6000,true,true,false);assert(!l.armed);
    l.reset();l.update(0xffffff00,true,true,false);l.update(300,true,true,true);l.update(700,true,true,false);assert(l.armed);
    l.update(710,false,false,false);assert(!l.armed);
    Guard g;Snapshot q{};q.ch[4]=q.ch[2]=1811;g.apply(q,50001,true);assert(g.trip && q.ch[2]==172 && q.ch[4]==172 && q.ch[0]==992);
    q.sampled=51000;q.ch[4]=q.ch[2]=1811;g.apply(q,52000,true);assert(g.trip && q.ch[2]==172);
    q.ch[4]=q.ch[2]=1811;g.apply(q,53000,true);assert(g.trip && q.ch[2]==172);
    q.ch[4]=q.ch[2]=172;g.apply(q,54000,true);assert(!g.trip);q.ch[4]=q.ch[2]=1811;g.apply(q,55000,false);assert(g.trip && q.ch[2]==172);
    puts("PASS held boot, high during press, dwell, deliberate arm, press-to-cut, lockout, time wrap, stale latch and module loss");
}
void replay(const char *path){
    us=4000000;CRSF r{};r.begin(20,21);ELRS e(r);e.update(false);e.update(false);
    send(r,packet({0x29,0xea,0xee,'T','X',0,'E','L','R','S',0,0,0,0,0,3,6,3,20,1}));e.update(false);r.commandQueue.clear();
    us+=550000;e.update(false);
    std::ifstream log(path);assert(log.good());int count=0;std::string line;
    while(std::getline(log,line)){
        if(line.find("Parsing param info packet:")!=0)continue;
        std::istringstream stream(line.substr(line.find(':')+1));unsigned x;Bytes p;
        while(stream>>std::hex>>x)p.push_back(x);
        assert(p.size()>=8 && p.back()==crc(p));crsfPacket cmd{};
        assert(r.commandQueue.pop(cmd) && cmd.data[2]==0x2c && cmd.data[5]==p[5]);
        us+=10000;send(r,p);e.update(false);count++;
    }
    auto &m=e.txModule.params;
    assert(e.ready() && m.paramCount==21 && count==27 && m[1].choicesCount==10);
    assert(!strcmp(m[20].label,"3.6.3 ISM2G4") && m[13].choicesCount==22 && m[1].type==CRSF_TEXT_SELECTION);
    printf("PASS ELRS 3.6.3 replay: %d frames, %d menu slots including multichunk choices\n",count,m.paramCount);
}
void profilesTest(){
    Handset h{};h.loadGlobalSettings(true);auto &s=h.globalSettings;
    // Defaults seed; slot not yet known
    assert(s.modelId==0 && s.elevonMix && !h.profileExists(0));
    // Store the active settings into slot 0, then diverge and switch back
    assert(h.storeProfile(0) && h.profileExists(0));
    int before[2];before[0]=s.deadband;before[1]=s.lowRatePct;
    s.deadband=60;s.lowRatePct=40;s.channelMode=3;
    assert(h.activeProfile()==0);
    assert(h.switchProfile(0) && s.deadband==before[0] && s.lowRatePct==before[1] && s.channelMode==2);
    // Empty slot rejects switching; out-of-range always rejects
    assert(!h.switchProfile(1) && !h.switchProfile(4) && !h.switchProfile(255));
    // Cross-slot copy: diverge, save into slot 1, switch, compare
    s.deadband=75;h.storeProfile(1);
    assert(h.switchProfile(0) && s.deadband==before[0]);
    assert(h.switchProfile(1) && s.deadband==75);
    h.switchProfile(0);
    // Factory reset restores defaults in RAM, does not touch the active slot
    h.factoryResetProfile(1);
    assert(h.profileExists(1) && s.deadband==before[0]); // active slot untouched
    assert(h.switchProfile(1) && s.deadband==25 && s.lowRatePct==65);
    h.switchProfile(0);
    // Envelope tamper detection: flip one byte inside the record, checksum must fail
    {
        ModelRecord rec{};rec.settings=s;strcpy(rec.name,"T");
        ModelEnvelope env{};sealModelEnvelope(env,rec);
        assert(verifyModelEnvelope(env));
        uint8_t *bytes=reinterpret_cast<uint8_t*>(&env);
        bytes[offsetof(ModelEnvelope,rec)+sizeof(ModelRecord)/2]^=0x40;
        assert(!verifyModelEnvelope(env));
    }
    // Wrong magic and wrong version rejected
    {
        ModelRecord rec{};ModelEnvelope env{};sealModelEnvelope(env,rec);
        env.magic^=1;assert(!verifyModelEnvelope(env));
        ModelEnvelope env2{};sealModelEnvelope(env2,rec);env2.version++;assert(!verifyModelEnvelope(env2));
    }
    // Name truncation safety: an unterminated fill must come back terminated
    {
        ModelRecord rec{};memset(rec.name,'A',sizeof rec.name);
        ModelEnvelope env{};sealModelEnvelope(env,rec);
        assert(env.rec.name[sizeof(env.rec.name)-1]=='\0');
    }
    // Hardened envelope: unterminated name in the record itself is rejected
    {
        ModelEnvelope env{};memset(&env,0,sizeof env);
        env.magic=MODEL_MAGIC;env.version=MODEL_VERSION;env.bytes=sizeof(ModelRecord);
        memset(env.rec.name,'A',sizeof env.rec.name); // no NUL anywhere
        env.checksum=0;
        assert(!verifyModelEnvelope(env));
        // Out-of-range stored slot rejected
        ModelEnvelope env2{};ModelRecord rec2{};rec2.settings=s;rec2.settings.modelId=9;
        sealModelEnvelope(env2,rec2);env2.rec.settings.modelId=9; // bypass seal normalization
        env2.checksum=0;
        assert(!verifyModelEnvelope(env2));
    }
    // Boot-restore: a fresh Handset with an empty store boots to slot 0 defaults;
    // after switching to slot 1, a re-created Handset restores slot 1.
    {
        Handset a{};a.loadGlobalSettings(true);a.loadProfiles();
        assert(a.activeProfile()==0 && a.globalSettings.deadband==25);
        assert(a.storeProfile(0) && a.storeProfile(1));
        assert(a.switchProfile(1) && a.globalSettings.deadband==25);
        a.globalSettings.deadband=55;a.storeProfile(1); // make slot 1 distinctive
        Handset b{};b.loadProfiles();
        assert(b.activeProfile()==1 && b.globalSettings.deadband==55);
        Preferences::failBlobReads=true;
        Handset failed{};assert(!failed.loadProfiles());
        Preferences::failBlobReads=false;
    }
    puts("PASS profiles: slots, switching, factory reset, tamper/magic/version rejection, name safety");
}
void profileMenuStartupTest(){
    Handset saved{};saved.loadProfiles();saved.loadGlobalSettings(true);
    saved.globalSettings.channelMode=3;
    saved.globalSettings.deadband=55;
    saved.globalSettings.reverse[AIL]=true;
    saved.globalSettings.subTrim[ELE]=-7;
    assert(saved.storeProfile(1) && saved.switchProfile(1));

    // Check the actual sketch initialization order as well as the resulting menu.
    std::ifstream sketch("ESP32C3-TX.ino");assert(sketch.good());
    std::string source((std::istreambuf_iterator<char>(sketch)),std::istreambuf_iterator<char>());
    auto load=source.find("transmitter.loadProfiles();");
    auto menu=source.find("transmitter.loadGlobalSettings(true);");
    assert(load!=std::string::npos && menu!=std::string::npos && load<menu);

    Handset restarted{};assert(restarted.loadProfiles());restarted.loadGlobalSettings(true);
    auto &s=restarted.globalSettings;auto &m=restarted.handsetSettingsMenu;
    assert(s.modelId==1 && s.channelMode==3 && s.deadband==55 && s.reverse[AIL] && s.subTrim[ELE]==-7);
    for(auto entry: {std::pair<const char*,int>{"Model",s.modelId}, {"Stick Mode",s.channelMode},
                     {"ADC Filter",s.adcFilter}, {"Deadband",s.deadband}, {"Elevon Mix",s.elevonMix},
                     {"Elevon InvL",s.elevonInvL}, {"Elevon InvR",s.elevonInvR},
                     {"Low Rate",s.lowRatePct}, {"Low Expo",s.lowRateExpo}, {"Launch Trim",s.launchReflexTrim},
                     {"Roll Weight",s.rollWeight}, {"Pitch Weight",s.pitchWeight},
                     {"Long Press",s.auxLongPress}, {"Volt Scale",s.voltageScale},
                     {"Center Idle",s.throttleCentered},
                     {"Ail Reverse",s.reverse[AIL]}, {"Ail Low",s.endpointLow[AIL]},
                     {"Ail High",s.endpointHigh[AIL]}, {"Ail Trim",s.subTrim[AIL]}, {"Ail Expo",s.expo[AIL]},
                     {"Ele Reverse",s.reverse[ELE]}, {"Ele Low",s.endpointLow[ELE]},
                     {"Ele High",s.endpointHigh[ELE]}, {"Ele Trim",s.subTrim[ELE]}, {"Ele Expo",s.expo[ELE]},
                     {"Thr Reverse",s.reverse[THR]}, {"Thr High",s.endpointHigh[THR]}, {"Thr Expo",s.expo[THR]},
                     {"Yaw Reverse",s.reverse[RUD]}, {"Yaw Low",s.endpointLow[RUD]},
                     {"Yaw High",s.endpointHigh[RUD]}, {"Yaw Trim",s.subTrim[RUD]}, {"Yaw Expo",s.expo[RUD]}}){
        int idx=m.findParamByLabel(entry.first);
        assert(idx>=0 && m[idx].currentVal==entry.second);
    }
    puts("PASS restored profile values match the startup settings menu");
}
int main(int argc,char**argv){assert(argc==2);protocol();queueDropsTest();passthroughStateTest();controlsTest();profilesTest();profileMenuStartupTest();replay(argv[1]);}
