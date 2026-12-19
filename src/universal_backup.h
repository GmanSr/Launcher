#pragma once
#include <Arduino.h>
#include <FS.h>
String singleAppFileHash(File &file);
String singleAppFileHash(const String& path);
bool singleAppVerifiedSnapshot(const String &path, uint32_t offset, uint32_t size, String &hash);
bool singleAppLegacyFullBackup(uint32_t size);
bool singleAppCompareFlash(File &file, uint32_t sourceOffset, uint32_t flashOffset, uint32_t size);
