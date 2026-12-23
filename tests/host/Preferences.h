#pragma once
#include "Arduino.h"
class Preferences {
    bool open=false,ro=false;
    std::map<std::string,int> vals;
public:
    void begin(const char*,bool readOnly){assert(!open);open=true;ro=readOnly;}
    void end(){assert(open);open=false;}
#define ACCESSOR(type,name) type get##name(const char*k,type d){assert(open && strlen(k)<=15);return vals.count(k)?type(vals[k]):d;} void put##name(const char*k,type v){assert(open && !ro && strlen(k)<=15);vals[k]=v;}
    ACCESSOR(int8_t,Char)
    ACCESSOR(uint8_t,UChar)
    ACCESSOR(int16_t,Short)
    ACCESSOR(uint16_t,UShort)
#undef ACCESSOR
};
