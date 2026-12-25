#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <deque>
#include <vector>
#include <string>
#include <map>
#include <cassert>
inline uint32_t us=0;
inline uint32_t micros(){return us;}
inline uint32_t millis(){return us/1000;}
#define SERIAL_8N1 0
#define OUTPUT_OPEN_DRAIN 0
#define HIGH 1
#define constrain(v,a,b) ((v)<(a)?(a):((v)>(b)?(b):(v)))
inline void pinMode(int,int){}
inline void digitalWrite(int,int){}
struct HardwareSerial {
    std::deque<uint8_t> rx;
    std::vector<uint8_t> tx;
    int available(){return int(rx.size());}
    int read(){int x=rx.front();rx.pop_front();return x;}
    void write(uint8_t *p,size_t n){tx.assign(p,p+n);}
    void write(uint8_t b){tx.push_back(b);}
    void flush(){}
    void begin(int baud,int,int in,int out){assert(baud==921600 && in==20 && out==21);}
    void updateBaudRate(uint32_t){}
    void println(const char*){}
};
inline HardwareSerial Serial,Serial0;
