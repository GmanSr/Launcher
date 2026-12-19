#include "universal_backup.h"
#include "universal_ui.h"
#include "sd_functions.h"
#include "display.h"
#include <esp_flash.h>
#include <mbedtls/sha256.h>
#include <globals.h>
#include <memory>
#include <algorithm>

namespace {
constexpr size_t kChunk=4096;
String digestString(const unsigned char *digest) {
    char hex[65];
    for(unsigned i=0;i<32;++i) snprintf(hex+i*2,3,"%02x",digest[i]);
    return String(hex);
}
}
String singleAppFileHash(File &file) {
    if (!file || !file.seek(0)) return "";
    std::unique_ptr<uint8_t[]> buf(new(std::nothrow) uint8_t[kChunk]);
    if(!buf) return "";
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    bool ok=mbedtls_sha256_starts(&ctx,0)==0;
    size_t remaining=file.size();
#ifdef ARDUINO_M5STACK_CARDPUTER
    singleAppStage("VERIFY","Checking file");
#endif
    while(ok && remaining) {
        const size_t n=std::min(remaining,kChunk);
        ok=file.read(buf.get(),n)==n && mbedtls_sha256_update(&ctx,buf.get(),n)==0;
        remaining-=n;
#ifdef ARDUINO_M5STACK_CARDPUTER
        singleAppProgress(file.size()-remaining,file.size());
#endif
    }
    unsigned char digest[32]={};
    if(ok) ok=mbedtls_sha256_finish(&ctx,digest)==0;
    mbedtls_sha256_free(&ctx);
    if(!file.seek(0)) ok=false;
    return ok?digestString(digest):String();
}
String singleAppFileHash(const String &path) {
    File file=SDM.open(path,FILE_READ);
    String hash=singleAppFileHash(file);
    if(file)file.close();
    return hash;
}

bool singleAppCompareFlash(File &file,uint32_t sourceOffset,uint32_t flashOffset,uint32_t size) {
    if(!file || sourceOffset>file.size() || size>file.size()-sourceOffset || !file.seek(sourceOffset)) return false;
    std::unique_ptr<uint8_t[]> buf(new(std::nothrow) uint8_t[kChunk*2]);
    if(!buf) return false;
    #ifdef ARDUINO_M5STACK_CARDPUTER
    singleAppStage("VERIFY","Checking flash");
#endif
    for(uint32_t i=0;i<size;) {
        size_t n=std::min<uint32_t>(kChunk,size-i);
        if(file.read(buf.get(),n)!=n ||
           esp_flash_read(nullptr,buf.get()+kChunk,flashOffset+i,n)!=ESP_OK ||
           memcmp(buf.get(),buf.get()+kChunk,n)!=0) return false;
        i+=n;
#ifdef ARDUINO_M5STACK_CARDPUTER
        singleAppProgress(i,size);
#endif
    }
    return true;
}

bool singleAppVerifiedSnapshot(const String &path,uint32_t offset,uint32_t size,String &hash) {
    hash="";
    if(!size || !setupSdCard() || SDM.exists(path)) return false;
    File out=SDM.open(path,FILE_WRITE);
    if(!out)return false;
    std::unique_ptr<uint8_t[]> buf(new(std::nothrow) uint8_t[kChunk]);
    bool ok=bool(buf);
#ifdef ARDUINO_M5STACK_CARDPUTER
    singleAppStage("BACKUP",offset==0?"Saving full flash":"Saving app settings");
#endif
    for(uint32_t i=0;ok && i<size;) {
        const size_t n=std::min<uint32_t>(kChunk,size-i);
        ok=esp_flash_read(nullptr,buf.get(),offset+i,n)==ESP_OK && out.write(buf.get(),n)==n;
        i+=n;
#ifdef ARDUINO_M5STACK_CARDPUTER
        singleAppProgress(i,size);
#else
        progressHandler(i,size);
#endif
    }
    out.flush();
    out.close();
    buf.reset();
    if(ok) {
        File in=SDM.open(path,FILE_READ);
        ok=in && in.size()==size && singleAppCompareFlash(in,0,offset,size);
        if(ok)hash=singleAppFileHash(in);
        if(in)in.close();
        ok=ok && !hash.isEmpty();
    }
    if(!ok)SDM.remove(path);
    return ok;
}
bool singleAppLegacyFullBackup(uint32_t size) {
    if(!setupSdCard()) return false;
    SDM.mkdir("/bkp");
    for(unsigned i=0;i<10000;++i) {
        String path=String("/bkp/migration-")+String(i)+".bin";
        if(SDM.exists(path))continue;
        String hash;
#ifndef ARDUINO_M5STACK_CARDPUTER
        displayRedStripe("Verifying full flash backup");
#endif
        if(!singleAppVerifiedSnapshot(path,0,size,hash))return false;
        // File is already verified byte-for-byte; hash is useful for offline recovery.
        File side=SDM.open(path+".sha256",FILE_WRITE);
        if(!side)return false;
        size_t n=side.print(hash);
        side.close();
        return n==64;
    }
    return false;
}
