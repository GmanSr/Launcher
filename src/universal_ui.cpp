#include "universal_ui.h"
#ifdef ARDUINO_M5STACK_CARDPUTER
#include "display.h"
#include "powerSave.h"
#include "idf/launcher_platform.h"
#include "utils.h"
#include <globals.h>
#include <algorithm>
#include <vector>

namespace {
constexpr int scale=2;
constexpr int lineStep=20;
constexpr uint16_t yellow=0xffe0;
constexpr uint16_t green=0x07e0;
constexpr int bodyY=43;
constexpr int pageLines=3;
unsigned lastPercent=101;
std::vector<String> wrap(const String &message) {
    const unsigned cols=std::max(1,(tftWidth-12)/(scale*LW));
    std::vector<String> lines;
    unsigned pos=0;
    while(pos<message.length()) {
        unsigned end=std::min<unsigned>(pos+cols,message.length());
        for(unsigned i=pos;i<end;++i)if(message[i]=='\n'){end=i;break;}
        if(end<message.length() && message[end]!=' ' && message[end]!='\n') {
            unsigned split=end;
            while(split>pos && message[split]!=' ')--split;
            if(split>pos)end=split;
        }
        lines.push_back(message.substring(pos,end));
        pos=end;
        while(pos<message.length() && (message[pos]==' ' || message[pos]=='\n'))++pos;
    }
    if(lines.empty())lines.push_back("");
    return lines;
}
void frame(const char *title,uint16_t color) {
    wakeUpScreen();
    tft->fillScreen(BLACK);
    tft->setTextColor(color,BLACK);
    tft->setTextSize(3);
    tft->drawCentreString(title,tftWidth/2,6,1);
    tft->drawLine(8,34,tftWidth-8,34,color);
    tft->setTextSize(scale);
    tft->setTextColor(WHITE,BLACK);
}
void restoreStyle() {
    tft->setTextSize(_fp);
    tft->setTextColor(FGCOLOR,BGCOLOR);
}
void body(const std::vector<String> &lines,unsigned first,unsigned count) {
    for(unsigned i=0;i<count && first+i<lines.size();++i)
        tft->drawCentreString(lines[first+i],tftWidth/2,bodyY+i*lineStep,1);
}
}
bool singleAppNotice(const char *title,const String &message,uint16_t color,bool confirmation) {
    const auto lines=wrap(message);
    for(unsigned i=0;i<lines.size();i+=pageLines) {
        frame(title,color);
        body(lines,i,pageLines);
        const bool final=i+pageLines>=lines.size();
        tft->drawCentreString(final?(confirmation?"ENTER yes / ESC no":"ENTER to continue"):"ENTER next / ESC",tftWidth/2,tftHeight-19,1);
        tft->display(false);
        launcherDelayMs(250);
        resetGlobals();
        while(true) {
            if(check(EscPress)) {
                resetGlobals();tft->fillScreen(BLACK);tft->display(false);restoreStyle();return false;
            }
            if(check(SelPress))break;
            wakeUpScreen();launcherDelayMs(15);
        }
    }
    resetGlobals();
    tft->fillScreen(BLACK);
    tft->display(false);
    restoreStyle();
    return true;
}
void singleAppStatus(const char *title,const String &detail,uint16_t color) {
    frame(title,color);
    body(wrap(detail),0,pageLines);
    tft->display(false);
    restoreStyle();
}
void singleAppStage(const char *title,const String &detail) {
    frame(title,yellow);
    body(wrap(detail),0,2);
    tft->drawRect(10,tftHeight-21,tftWidth-20,14,green);
    lastPercent=101;
    singleAppProgress(0,1);
}
void singleAppProgress(size_t done,size_t total) {
    wakeUpScreen();
    if(!total)return;
    unsigned percent=std::min<uint64_t>(100,(uint64_t(done)*100)/total);
    if(percent==lastPercent){launcherDelayMs(1);return;}
    lastPercent=percent;
    tft->fillRect(0,87,tftWidth,21,BLACK);
    tft->setTextColor(WHITE,BLACK);
    tft->setTextSize(scale);
    tft->drawCentreString(String(percent)+"%",tftWidth/2,88,1);
    const int width=tftWidth-24;
    tft->fillRect(12,tftHeight-19,width,10,BLACK);
    tft->fillRect(12,tftHeight-19,width*percent/100,10,green);
    tft->display(false);
    restoreStyle();
    launcherDelayMs(1);
}
#endif
