/* NanoTX F-16XL — ESP32-C3 ELRS handset firmware.
 * Derived from dbloemhard's ESP32C3-TX, itself from kkbin505's SimpleTX.
 * GPL-3.0-or-later. See LICENSE. No warranty. Bench validation required.
 * Arduino ESP32-C3, USB CDC On Boot Enabled, U8g2. No BLE on this profile.
 */
#include <Arduino.h>
#include <Preferences.h>
#include <esp_timer.h>
#include <esp_task_wdt.h>
#include "hardware.h"
#include "flight.h"
#include "oled.h"
#if !ARDUINO_USB_CDC_ON_BOOT
#error Enable Tools > USB CDC On Boot. UART0 is reserved for the radio.
#endif
#ifndef CONFIG_IDF_TARGET_ESP32C3
#error This PCB profile requires ESP32-C3.
#endif

// Only radioTask touches UART0. The UI owns its own menu queues and mirror.
struct Report {
    crsfLinkStats link;
    crsfBatteryTelemetry battery;
    uint32_t errors, missed, peakLate, nominal, stamp, drops;
    bool module, telemetry, sync, trip;
};
Handset transmitter;
CRSF mirror, radio;
ELRS elrs(mirror);
Report state{};
QueueHandle_t outputs, reports, commands, responses;
SemaphoreHandle_t framebuffer;
TaskHandle_t radioHandle, displayHandle;
esp_timer_handle_t timerHandle;
flight::Snapshot frame;
flight::ArmLock lockState;
flight::Calibration calibration, trial;
flight::Filter filters[4];
const uint8_t pins[4]={STICK_LEFT_X,STICK_LEFT_Y,STICK_RIGHT_X,STICK_RIGHT_Y};
int sticks[4]{}, instant[4]{}, raw[4]{};
bool calibrated=false, calibrating=false, lowRate=false, reflex=false;
bool profileLoadError=false;
float txV=0;
uint32_t calStart=0, armedAt=0, noticeAt=0;
const char *notice="";
volatile uint32_t dropsCommands=0, dropsResponses=0;
bool wdtSubscribed=false;
volatile bool passthroughRequested=false; // set by USB CLI, consumed by radioTask
volatile bool passthroughExit=false;      // set by BOOT press
volatile uint32_t passthroughBaud=115200; // CLI-selected bridge baud

void wakeRadio(void*) { xTaskNotifyGive(radioHandle); }
void radioTask(void*) {
    if(wdtSubscribed)esp_task_wdt_add(nullptr);
    radio.begin(ELRS_RX,ELRS_TX);
    uint32_t due=micros(),missed=0,peakLate=0;
    flight::Guard guard;
    flight::Snapshot latest{};
    for(auto &v:latest.ch)v=172;
    latest.ch[0]=latest.ch[1]=latest.ch[3]=992;
    for(;;) {
        if(wdtSubscribed)esp_task_wdt_reset();
        // Passthrough suspends all RC/config traffic; the module UART is a raw
        // pipe between USB and the radio until the request is cleared. The
        // guard already guarantees a disarmed snapshot leaves the queues.
        if(passthroughRequested) {
            if(!radio.passthroughActive())radio.passthroughBegin(passthroughBaud);
            Report r{radio.linkStats,radio.rxBattery,radio.crcErrorCount,missed,peakLate,
                     radio.nominalUs(),millis(),dropsCommands+dropsResponses+radio.commandQueueDropCount+radio.telemetryQueueDropCount,radio.moduleConnected,
                     radio.telemetryActive,radio.crsfShotLocked,guard.trip};
            xQueueOverwrite(reports,&r);
            radio.passthroughService();
            if(passthroughExit) {
                radio.passthroughEnd();
                passthroughExit=false;
                passthroughRequested=false;
                due=micros()+CRSF_TIME_BETWEEN_FRAMES_US;
            }
            vTaskDelay(1); // yield: raw bridge must not starve the UI task
        } else {
        const uint32_t now=micros();
        const uint32_t late=now-due;
        if(int32_t(late)>0 && late>peakLate)peakLate=late;
        xQueueReceive(outputs,&latest,0);
        auto safe=latest;
        guard.apply(safe,now,radio.moduleConnected);
        radio.crsfSendChannels(safe.ch);
        crsfPacket cmd{};
        if(safe.ch[AUX1]==172 && xQueueReceive(commands,&cmd,0)==pdTRUE) {
            radio.crsfQueuePacket(cmd.data,cmd.length);
            radio.crsfSendQueuedCommand(); // extra short config packet, never replaces RC
        }
        radio.crsfReadTelemetry();
        while(radio.telemetryQueue.pop(cmd))if(xQueueSend(responses,&cmd,0)!=pdTRUE)dropsResponses=dropsResponses+1;
        uint32_t period=radio.crsfNextInterval();
        due=flight::advance(due,now,period,missed);
        Report r{radio.linkStats,radio.rxBattery,radio.crcErrorCount,missed,peakLate,
                 radio.nominalUs(),millis(),dropsCommands+dropsResponses+radio.commandQueueDropCount+radio.telemetryQueueDropCount,radio.moduleConnected,
                 radio.telemetryActive,radio.crsfShotLocked,guard.trip};
        xQueueOverwrite(reports,&r);
        int32_t wait=int32_t(due-micros());
        if(wait<60){++missed;due=micros()+period;wait=period;}
        if(esp_timer_start_once(timerHandle,wait)==ESP_OK)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        else {due=micros()+period;vTaskDelay(1);}
        } // end normal-traffic branch
    }
}
void displayTask(void*) {
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        flushDisplay();  // sole physical flush after startup (panel U8g2 instance)
        xSemaphoreGive(framebuffer);
    }
}

struct Button {
    bool seen=false,down=false;
    uint32_t at=0;
    uint32_t poll(bool pressed,uint32_t now){
        if(!seen){seen=!pressed;return 0;}
        if(pressed && !down){down=true;at=now;}
        if(!pressed && down){down=false;return now-at;}
        return 0;
    }
} bootKey,modeKey;

int samplePin(uint8_t pin){
    int v[10]; for(int &n:v)n=analogRead(pin);
    return flight::trimmed(v);
}
void acquire(){
    const auto &s=transmitter.globalSettings;
    for(int i=0;i<4;i++){
        raw[i]=samplePin(pins[i]);
        int sign=1;
#ifdef RIGHTX_REVERSE
        if(i==RIGHTX)sign=-1;
#endif
#ifdef RIGHTY_REVERSE
        if(i==RIGHTY)sign=-1;
#endif
#ifdef LEFTX_REVERSE
        if(i==LEFTX)sign=-1;
#endif
#ifdef LEFTY_REVERSE
        if(i==LEFTY)sign=-1;
#endif
        instant[i]=sign*calibration.axis[i].scale(raw[i]);
        sticks[i]=sign*calibration.axis[i].scale(filters[i].step(raw[i],s.adcFilter));
    }
    static uint32_t last=0;
    if(millis()-last>=100){last=millis();txV=float(samplePin(ANALOG_PIN_VOLTAGE))/flight::bound(s.voltageScale,100,2000);}
}
void message(const char *text){notice=text;noticeAt=millis();}

// ---------------------------------------------------------------------------
// USB bench CLI. Line-oriented commands on the CDC console, disarmed only:
//   status            link summary
//   model N           switch to profile slot N (0-based)
//   save              persist current settings into the active slot
//   reset N           factory-reset slot N in RAM (persist with 'model N;save')
//   passthrough [baud] raw UART bridge to the radio module (exit: BOOT button)
//   log               one-line telemetry snapshot
// While the bridge is up the CLI never reads the stream: the radio task owns
// Serial, and an in-band escape would risk corrupting binary firmware uploads.
// ---------------------------------------------------------------------------
char cliBuf[48];
uint8_t cliLen=0;

void cliPrint(const char *s){Serial.println(s);}

void cliStatus(){
    char b[96];
    snprintf(b,sizeof b,"mod=%s lq=%u rssi=%d snr=%d tlm=%s bat=%.1fV txV=%.2f armed=%d prof=%u",
             state.module?"yes":"no",state.link.uplinkLQ,state.link.uplinkRssi1,
             state.link.uplinkSNR,state.telemetry?"yes":"no",
             state.battery.active?state.battery.voltageV:0.0,txV,lockState.armed,
             transmitter.activeProfile());
    cliPrint(b);
}

void benchCli() {
    if(passthroughRequested)return; // radio task owns Serial while bridging
    while(Serial.available()>0){
        int c=Serial.read();
        if(c<0)break;
        if(c=='\n'||c=='\r'){
            cliBuf[cliLen]=0;
            if(cliLen){
                char cmd[16];int arg=-1;
                int n=sscanf(cliBuf,"%15s %d",cmd,&arg);
                if(!strcmp(cmd,"status"))cliStatus();
                else if(!strcmp(cmd,"log"))cliStatus();
                else if(!strcmp(cmd,"model")&&n==2){
                    bool ok=!lockState.armed && arg>=0 && arg<MODEL_PROFILE_COUNT && transmitter.switchProfile(uint8_t(arg));
                    cliPrint(ok?"MODEL SET":"MODEL BUSY/INVALID");
                }
                else if(!strcmp(cmd,"save")){
                    bool ok=!lockState.armed && transmitter.storeProfile(transmitter.activeProfile());
                    cliPrint(ok?"SAVED":"SAVE BUSY/INVALID");
                }
                else if(!strcmp(cmd,"reset")&&n==2){
                    bool ok=!lockState.armed && arg>=0 && arg<MODEL_PROFILE_COUNT;
                    if(ok)transmitter.factoryResetProfile(uint8_t(arg));
                    cliPrint(ok?"RESET IN RAM":"BUSY/INVALID");
                }
                else if(!strcmp(cmd,"passthrough")){
                    if(lockState.armed){cliPrint("DISARM FIRST");}
                    else if(!state.module){cliPrint("NO MODULE");}
                    else if(n==2 && (arg<9600 || arg>2000000)){cliPrint("BAD BAUD");}
                    else {passthroughBaud=uint32_t(n==2?arg:115200);passthroughExit=false;passthroughRequested=true;cliPrint("PASSTHROUGH ON (BOOT exits)");}
                }
                else if(!strcmp(cmd,"help"))cliPrint("status log model N save reset N passthrough [baud]");
                else cliPrint("ERR");
                cliLen=0;
            }
            continue;
        }
        if(cliLen<sizeof cliBuf-1)cliBuf[cliLen++]=(char)c;
        else cliLen=0; // overflow: drop the line
    }
}
void runCalibration(uint32_t elapsed){
    static uint32_t sums[4],count;
    static int minCenter[4],maxCenter[4];
    if(elapsed<1000){
        count=0;trial=flight::Calibration{};
        for(int i=0;i<4;i++){sums[i]=0;minCenter[i]=4095;maxCenter[i]=0;}
    } else if(elapsed<6000){
        ++count;
        for(int i=0;i<4;i++){
            sums[i]+=raw[i];trial.axis[i].mid=sums[i]/count;
            if(raw[i]<minCenter[i])minCenter[i]=raw[i];
            if(raw[i]>maxCenter[i])maxCenter[i]=raw[i];
        }
    } else if(elapsed<21000){
        for(int i=0;i<4;i++){
            if(raw[i]<trial.axis[i].lo)trial.axis[i].lo=raw[i];
            if(raw[i]>trial.axis[i].hi)trial.axis[i].hi=raw[i];
        }
    } else {
        bool ok=count>=100 && trial.valid();
        for(int i=0;i<4;i++)if(maxCenter[i]-minCenter[i]>160)ok=false;
        Preferences p;
        if(ok){
            flight::CalRecord rec{};
            rec.cal=trial;
            flight::seal(rec);
            ok=p.begin("nano_cal1",false) && p.putBytes("rec",&rec,sizeof rec)==sizeof rec;
            p.end();
        }
        if(ok){calibration=trial;calibrated=true;}
        else calibrated=false;
        for(auto &f:filters)f=flight::Filter{};
        message(ok?"CAL SAVED":"CAL FAILED");
        calibrating=false; lockState.reset();
    }
}
uint8_t stickNavigation(uint32_t now){
    static int last=0;
    static uint32_t since=0;
    static bool ready=false;
    int x=sticks[RIGHTX],y=sticks[RIGHTY];
    int dir=y>512?1:y< -512?2:x< -512?3:x>512?4:0;
    if(dir!=last){last=dir;since=now;}
    if(now-since>=100){
        if(!dir)ready=true;
        else if(ready){ready=false;return dir;}
    }
    return 0;
}
void controls(uint32_t now){
    auto &s=transmitter.globalSettings;
    bool bridging=passthroughRequested;
    bool armDown=digitalRead(DIGITAL_PIN_SWITCH_ARM)==LOW;
    uint32_t boot=bootKey.poll(digitalRead(DIGITAL_PIN_BUTTON)==LOW,now);
    uint32_t mode=modeKey.poll(digitalRead(DIGITAL_PIN_SWITCH_AUX2)==LOW,now);
    if(bridging){
        if(boot>=BTN_SHORT_PRESS)passthroughExit=true; // BOOT ends the raw bridge
        lockState.reset();
        return;
    }
    bool idle=flight::demand(s,sticks)==0 && flight::demand(s,instant)==0;
    bool wasArmed=lockState.armed;
    bool eligible=calibrated && !calibrating && currentScreen==MAIN_PAGE &&
                  state.module && !state.trip && now-state.stamp<100 &&
                  (wasArmed || (bootKey.seen && modeKey.seen && !bootKey.down && !modeKey.down && !boot && !mode));
    if(lockState.update(now,eligible,idle,armDown))message(idle?"ARM RETRY":"THR HIGH!");
    if(wasArmed && !lockState.armed){reflex=false;message("CUT");}
    if(!wasArmed && lockState.armed){armedAt=now;notice="";}
    if(calibrating) {runCalibration(now-calStart);return;}
    if(armDown || wasArmed!=lockState.armed)return;
    if(currentScreen==MAIN_PAGE && mode>=BTN_SHORT_PRESS){
        if(mode>=s.auxLongPress){if(s.elevonMix)reflex=!reflex;}
        else lowRate=!lowRate;
    }
    if(lockState.armed)return;
    int nav=stickNavigation(now);
    if(mode>=BTN_SHORT_PRESS && currentScreen!=MAIN_PAGE)nav=5;
    if(boot>=BTN_SHORT_PRESS)nav=boot>=BTN_LONG_PRESS?7:6;
    if(currentScreen==ELRS_STATS && nav==7 && !elrs.ready())return;
    if(currentScreen==ELRS_MENU && !elrs.ready()){
        if(!state.module || nav==6){currentScreen=ELRS_STATS;menuState=MENU_BROWSE;}
        return;
    }
    if(nav)handleNavigation(nav,transmitter,elrs,calibrating);
    if(!s.elevonMix)reflex=false;
    if(calibrating){calStart=now;calibrated=false;reflex=false;lockState.reset();runCalibration(0);}
}
void render(uint32_t now){
    static uint32_t lastDraw=0;
    if(now-lastDraw<100)return;
    lastDraw=now;
    if(calibrating){
        uint32_t t=now-calStart;
        drawCalibrationScreen(t<1000?1:t<6000?2:3,((t<6000?6000:21000)-t+999)/1000,raw);
    } else switch(currentScreen){
    case MAIN_PAGE: {
        const char *flag=now-noticeAt<1800 && *notice ? notice : !calibrated?"CAL REQUIRED":
            !state.module?"NO MODULE":state.trip?"INPUT STALE":
            !lockState.armed && flight::demand(transmitter.globalSettings,sticks)?"THR HIGH!":profileLoadError?"PROFILE ERR":"";
        drawHomeScreen(txV,mirror,lockState.armed,lowRate,reflex,flag,
                       lockState.armed?(now-armedAt)/1000:0,flight::demand(transmitter.globalSettings,sticks));
        break;}
    case ELRS_STATS:drawElrsStatsScreen(elrs,mirror);break;
    case CHANNEL_OUTPUTS:drawChannelOutputsScreen(frame.ch,172,1811,transmitter.globalSettings.elevonMix);break;
    case CHANNEL_MENU:drawMenuScreen(transmitter.handsetSettingsMenu);break;
    case ELRS_MENU:drawMenuScreen(elrs.txModule.params);break;
    case MODEL_FINDER:drawModelFinderScreen(state.link.uplinkRssi1,state.telemetry,flight::bound((state.link.uplinkRssi1+110)*100/70,0,100));break;
    case DIAGNOSTICS:drawDiagnostics(state.nominal,state.peakLate,state.missed,state.errors,state.drops+mirror.commandQueueDropCount+mirror.telemetryQueueDropCount);break;
    default:display.clearBuffer();break;
    }
    // Hand the finished frame to the panel. If the previous flush is still on the
    // wire, drop this frame instead of blocking the control loop on I2C.
    if(xSemaphoreTake(framebuffer,0)!=pdTRUE)return;
    copyFrameToPanel();
    xTaskNotifyGive(displayHandle);
}
void setup(){
    analogReadResolution(12);analogSetAttenuation(ADC_11db);
    // One watchdog covers loop() and the CRSF task; display flush is intentionally not subscribed.
    // IDF5 config-struct API; the legacy two-arg form was removed in esp32 core 3.x.
    esp_task_wdt_config_t wdt{.timeout_ms=3000,.idle_core_mask=0,.trigger_panic=true};
    if(esp_task_wdt_init(&wdt)==ESP_OK||esp_task_wdt_reconfigure(&wdt)==ESP_OK){
        wdtSubscribed=true;
        esp_task_wdt_add(nullptr); // loop() task
    }
    for(auto pin:pins)pinMode(pin,INPUT);
    pinMode(ANALOG_PIN_VOLTAGE,INPUT);
    pinMode(DIGITAL_PIN_SWITCH_ARM,INPUT_PULLUP);pinMode(DIGITAL_PIN_SWITCH_AUX2,INPUT_PULLUP);
    pinMode(DIGITAL_PIN_BUTTON,INPUT_PULLUP);pinMode(DIGITAL_PIN_LED,OUTPUT);
    digitalWrite(DIGITAL_PIN_LED,HIGH);
    Preferences p;
    flight::CalRecord rec{};
    calibrated=p.begin("nano_cal1",true) && p.getBytes("rec",&rec,sizeof rec)==sizeof rec && flight::verify(rec);
    p.end();
    if(calibrated)calibration=rec.cal;
    profileLoadError=!transmitter.loadProfiles(); // also restores the last active model slot
    transmitter.loadGlobalSettings(true);
    lowRate=false;reflex=false; // profiles must never power up with stale switch state
    initDisplay();drawBootLogo();display.sendBuffer();
    framebuffer=xSemaphoreCreateBinary();
    outputs=xQueueCreate(1,sizeof(flight::Snapshot));reports=xQueueCreate(1,sizeof(Report));
    commands=xQueueCreate(8,sizeof(crsfPacket));responses=xQueueCreate(8,sizeof(crsfPacket));
    if(!outputs||!reports||!commands||!responses||!framebuffer)abort();
    xSemaphoreGive(framebuffer);
    esp_timer_create_args_t args{};args.callback=wakeRadio;args.name="nanoTX";
    ESP_ERROR_CHECK(esp_timer_create(&args,&timerHandle));
    if(xTaskCreate(displayTask,"oled",4096,nullptr,1,&displayHandle)!=pdPASS)abort();
    if(xTaskCreate(radioTask,"crsf",6144,nullptr,6,&radioHandle)!=pdPASS)abort();
}
void loop(){
    if(wdtSubscribed)esp_task_wdt_reset();
    benchCli();
    frame.sampled=micros(); // A delayed acquisition must not refresh the watchdog.
    acquire();
    xQueueReceive(reports,&state,0);
    mirror.linkStats=state.link;mirror.rxBattery=state.battery;mirror.moduleConnected=state.module;
    mirror.telemetryActive=state.telemetry;mirror.crsfShotLocked=state.sync;
    uint32_t now=millis();controls(now);
    flight::mix(transmitter.globalSettings,sticks,lowRate,reflex,lockState.armed,frame.ch);
    if(!calibrated || calibrating || currentScreen==CHANNEL_MENU || currentScreen==ELRS_MENU){
        frame.ch[0]=frame.ch[1]=frame.ch[3]=992;frame.ch[2]=frame.ch[4]=172;
    }
    xQueueOverwrite(outputs,&frame);
    if(!lockState.armed){
        crsfPacket pkt{};
        if(xQueueReceive(responses,&pkt,0)==pdTRUE && !mirror.telemetryQueue.push(pkt.data,pkt.length))++mirror.telemetryQueueDropCount;
        elrs.update(currentScreen==ELRS_MENU);
        if(mirror.commandQueue.pop(pkt)){if(xQueueSend(commands,&pkt,0)!=pdTRUE)dropsCommands=dropsCommands+1;}
    }
    bool warn=!state.telemetry || !state.link.uplinkLQ || (txV>1 && txV<WARNING_VOLTAGE) ||
              (state.battery.active && state.battery.voltageV>9 && state.battery.voltageV<14.0f);
    if(passthroughRequested)warn=true; // visible: LED strobes while the radio is a raw pipe
    digitalWrite(DIGITAL_PIN_LED,(warn ? ((now/200)&1) : lockState.armed)?LOW:HIGH);
    render(now);
    vTaskDelay(1);
}
