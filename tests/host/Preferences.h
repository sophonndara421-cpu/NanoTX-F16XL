#pragma once
#include "Arduino.h"
class Preferences {
    bool open=false,ro=false;
    std::map<std::string,int> vals;                       // scalar accessors
    std::map<std::string,std::vector<uint8_t>> blobs;     // byte-blob accessors
public:
    inline static bool failBlobReads=false;
    bool begin(const char*,bool readOnly){assert(!open);open=true;ro=readOnly;return open;}
    void end(){assert(open);open=false;}
    bool isKey(const char* k){assert(open);return vals.count(k) || blobs.count(k);}
#define ACCESSOR(type,name) type get##name(const char*k,type d){assert(open && strlen(k)<=15);return vals.count(k)?type(vals[k]):d;} void put##name(const char*k,type v){assert(open && !ro && strlen(k)<=15);vals[k]=v;}
    ACCESSOR(int8_t,Char)
    ACCESSOR(uint8_t,UChar)
    ACCESSOR(int16_t,Short)
    ACCESSOR(uint16_t,UShort)
#undef ACCESSOR
    // True byte-blob round-trip, mirroring the ESP32 Preferences semantics:
    // getBytes returns zero when the key is absent or the buffer is too small.
    size_t getBytes(const char*k,void* dst,size_t max){
        assert(open && strlen(k)<=15);
        auto it=blobs.find(k);
        if(it==blobs.end())return 0;
        if(failBlobReads)return 0;
        size_t n=it->second.size();
        if(n>max)return 0;
        memcpy(dst,it->second.data(),n);
        return n;
    }
    size_t putBytes(const char*k,const void* src,size_t n){
        assert(open && !ro && strlen(k)<=15);
        auto &v=blobs[k];
        v.assign(static_cast<const uint8_t*>(src),static_cast<const uint8_t*>(src)+n);
        return n;
    }
};
